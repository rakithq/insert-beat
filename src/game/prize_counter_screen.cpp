#include "game/prize_counter_screen.hpp"

#include "game/audio.hpp"
#include "game/card_view.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> PrizeCounterScreen::create(rkui_context* ui, Audio& audio,
                                                   const std::string& assets_folder,
                                                   rules::Way& way, std::string_view focus) {
    std::unique_ptr<PrizeCounterScreen> screen(new PrizeCounterScreen(ui, audio, way, focus));
    return screen->load(assets_folder + "ui/prize_counter.html") ? std::move(screen) : nullptr;
}

PrizeCounterScreen::PrizeCounterScreen(rkui_context* ui, Audio& audio, rules::Way& way,
                                       std::string_view focus)
    : Screen(ui, "prize_counter"), audio_(&audio), way_(&way), first_focus_(focus) {
    const bool taken_out = focus == "take-out" && !can_buy(rules::Prize::take_out);
    if (focus.empty() || taken_out) {
        first_focus_ = first_open_prize();
    }
    bind("health", &way_->state().health);
    bind("most_health", &rules::most_health);
    bind("health_percent", &health_percent_);
    bind("tokens", &way_->state().tokens);
    bind("has_chosen", &has_chosen_);
    bind_cards();
    bind_services();
    add_functions();
}

void PrizeCounterScreen::bind_cards() {
    rkui_list cards{};
    cards.user_data = this;
    cards.count = [](void* screen) {
        return static_cast<std::uint32_t>(
            static_cast<const PrizeCounterScreen*>(screen)->way_->state().cards_for_sale.size());
    };
    cards.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const auto& screen = *static_cast<const PrizeCounterScreen*>(user_data);
        const rules::WayState& state = screen.way_->state();
        bind_card(item, state.cards_for_sale.at(place));
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "chosen",
                   screen.chosen_ == Chosen{.prize = rules::Prize::card, .place = place});
        bind_value(item, "price", rules::price_of(rules::Prize::card));
        bind_value(item, "dark", !screen.can_buy(rules::Prize::card));
        // Only one card for each visit, so the other two are not for sale any more.
        const bool other_bought = state.bought_card && state.bought_card != place;
        bind_value(item, "reason",
                   other_bought ? "one_card" : screen.reason_against(rules::Prize::card));
        bind_value(item, "short", screen.way_->tokens_short_of(rules::Prize::card));
    };
    bind("cards", cards);
}

void PrizeCounterScreen::bind_services() {
    rkui_list list{};
    list.user_data = this;
    list.count = [](void* /*screen*/) { return static_cast<std::uint32_t>(services.size()); };
    list.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const auto& screen = *static_cast<const PrizeCounterScreen*>(user_data);
        const Service& service = services.at(place);
        bind_value(item, "id", service.id);
        bind_value(item, "name", service.name);
        bind_value(item, "chosen", screen.chosen_ == Chosen{.prize = service.prize});
        bind_value(item, "amount", rules::health_of_a_prize);
        bind_value(item, "price", rules::price_of(service.prize));
        bind_value(item, "dark", !screen.can_buy(service.prize));
        bind_value(item, "reason", screen.reason_against(service.prize));
        bind_value(item, "short", screen.way_->tokens_short_of(service.prize));
    };
    bind("services", list);
}

void PrizeCounterScreen::add_functions() {
    add_function(
        "press_card",
        [](void* screen, const rkui_call* call) {
            if (const std::optional<std::size_t> place = place_in(*call)) {
                static_cast<PrizeCounterScreen*>(screen)->press_card(*place);
            }
        },
        this);
    add_function(
        "press_service",
        [](void* user_data, const rkui_call* call) {
            auto& screen = *static_cast<PrizeCounterScreen*>(user_data);
            if (call->argument_count == 1 && call->arguments[0].type == RKUI_VALUE_STRING) {
                const std::string_view id(call->arguments[0].string,
                                          call->arguments[0].string_length);
                id == "health" ? screen.press_health() : screen.press_take_out();
            }
        },
        this);
    add_function(
        "put_down",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<PrizeCounterScreen*>(screen)->chosen_.reset();
        },
        this);
    add_function(
        "open_your_cards",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<PrizeCounterScreen*>(screen)->choose(Choice::your_cards);
        },
        this);
    add_function(
        "go_on",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<PrizeCounterScreen*>(screen)->go_on();
        },
        this);
}

void PrizeCounterScreen::advance(float /*delta_time*/) {
    constexpr float all = 100.0F;
    has_chosen_ = chosen_.has_value();
    health_percent_ =
        all * static_cast<float>(way_->state().health) / static_cast<float>(rules::most_health);
}

const char* PrizeCounterScreen::reason_against(rules::Prize prize) const noexcept {
    switch (way_->obstacle_to(prize)) {
    case rules::Obstacle::none:
        return "";
    case rules::Obstacle::bought:
        return "bought";
    case rules::Obstacle::full_health:
        return "full_health";
    case rules::Obstacle::small_pack:
        return "small_pack";
    case rules::Obstacle::too_few_tokens:
        return "short";
    }
    return "";
}

std::string PrizeCounterScreen::first_open_prize() const {
    if (can_buy(rules::Prize::card)) {
        return "card-0";
    }
    for (const Service& service : services) {
        if (can_buy(service.prize)) {
            return service.id;
        }
    }
    return "go-on";
}

bool PrizeCounterScreen::is_second_press(rules::Prize prize, std::size_t place) {
    const Chosen pressed{.prize = prize, .place = place};
    const bool second = chosen_ == pressed;
    chosen_.reset();
    if (!second && can_buy(prize)) {
        chosen_ = pressed;
    }
    return second;
}

void PrizeCounterScreen::press_card(std::size_t place) {
    if (is_second_press(rules::Prize::card, place) && way_->buy_card(place)) {
        show_bought_prize();
    }
}

void PrizeCounterScreen::press_health() {
    if (is_second_press(rules::Prize::health, 0) && way_->buy_health()) {
        show_bought_prize();
    }
}

void PrizeCounterScreen::show_bought_prize() {
    audio_->play("power");
    move_focus(first_open_prize());
}

void PrizeCounterScreen::press_take_out() {
    chosen_.reset();
    if (can_buy(rules::Prize::take_out)) {
        choose(Choice::take_out);
    }
}

void PrizeCounterScreen::go_on() {
    if (choice() == Choice::none && way_->leave_prize_counter()) {
        choose(Choice::go_on);
    }
}

} // namespace insert_beat::game
