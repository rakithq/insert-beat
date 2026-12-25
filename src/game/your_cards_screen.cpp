#include "game/your_cards_screen.hpp"

#include "game/audio.hpp"
#include "game/card_view.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/way.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::game {

namespace {

// way.css has the same number.
constexpr std::size_t columns = 6;

// The place of the card in the table of all cards.
std::ptrdiff_t rank_of(const rules::Card& card) {
    return std::ranges::find(rules::cards::all, std::string_view(card.id),
                             [](const rules::Card& other) { return std::string_view(other.id); }) -
           rules::cards::all.begin();
}

// The value of -rk-nav-down for the card at this place. When the last row is shorter,
// the last card is below all cards that have none below them.
std::string card_below(std::size_t place, std::size_t count) {
    const std::size_t last = count - 1;
    if (place / columns == last / columns) {
        return "auto";
    }
    return std::format("#card-{}", std::min(place + columns, last));
}

std::string card_above(std::size_t place) {
    return place < columns ? "#back" : std::format("#card-{}", place - columns);
}

} // namespace

std::unique_ptr<Screen> YourCardsScreen::create(rkui_context* ui, Audio& audio,
                                                const std::string& assets_folder, rules::Way& way,
                                                Use use) {
    std::unique_ptr<YourCardsScreen> screen(new YourCardsScreen(ui, audio, way, use));
    return screen->load(assets_folder + "ui/your_cards.html") ? std::move(screen) : nullptr;
}

YourCardsScreen::YourCardsScreen(rkui_context* ui, Audio& audio, rules::Way& way, Use use)
    : Screen(ui, "your_cards"), audio_(&audio), way_(&way),
      count_(static_cast<std::int32_t>(way.state().pack.size())),
      price_(rules::price_of(rules::Prize::take_out)), takes_out_(use == Use::take_out) {
    for (const rules::Card& card : way.state().pack) {
        cards_.push_back({.card = card, .place_in_pack = cards_.size()});
    }
    std::ranges::stable_sort(cards_, {}, [](const PackCard& row) { return rank_of(row.card); });
    bind("count", &count_);
    bind("price", &price_);
    bind("tokens", &way_->state().tokens);
    bind("takes_out", &takes_out_);
    bind("has_chosen", &has_chosen_);
    bind_cards();
    add_function(
        "press_card",
        [](void* screen, const rkui_call* call) {
            if (const std::optional<std::size_t> place = place_in(*call)) {
                static_cast<YourCardsScreen*>(screen)->press_card(*place);
            }
        },
        this);
    add_function(
        "go_back",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<YourCardsScreen*>(screen)->go_back();
        },
        this);
    add_function(
        "put_down",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<YourCardsScreen*>(screen)->put_down();
        },
        this);
}

void YourCardsScreen::bind_cards() {
    rkui_list cards{};
    cards.user_data = this;
    cards.count = [](void* screen) {
        return static_cast<std::uint32_t>(
            static_cast<const YourCardsScreen*>(screen)->cards_.size());
    };
    cards.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const auto& screen = *static_cast<const YourCardsScreen*>(user_data);
        bind_card(item, screen.cards_[place].card);
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "chosen", screen.chosen_ == place);
        bind_value(item, "above", card_above(place).c_str());
        bind_value(item, "below", card_below(place, screen.cards_.size()).c_str());
    };
    bind("cards", cards);
}

void YourCardsScreen::advance(float /*delta_time*/) {
    has_chosen_ = chosen_.has_value();
}

void YourCardsScreen::press_card(std::size_t place) {
    if (choice() != Choice::none || place >= cards_.size()) {
        return;
    }
    if (takes_out_ && chosen_ == place) {
        if (way_->take_out_card(cards_[place].place_in_pack)) {
            audio_->play("power");
            go_back();
        }
        return;
    }
    if (takes_out_) {
        chosen_ = place;
    }
    // A press with the mouse does not scroll to a card that is only partly visible.
    move_focus(std::format("card-{}", place));
}

void YourCardsScreen::go_back() {
    choose(Choice::go_on);
}

void YourCardsScreen::put_down() {
    if (chosen_) {
        chosen_.reset();
    } else {
        go_back();
    }
}

} // namespace insert_beat::game
