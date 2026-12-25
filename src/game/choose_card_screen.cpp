#include "game/choose_card_screen.hpp"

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

std::unique_ptr<Screen> ChooseCardScreen::create(rkui_context* ui, Audio& audio,
                                                 const std::string& assets_folder, rules::Way& way,
                                                 std::string_view focus) {
    std::unique_ptr<ChooseCardScreen> screen(new ChooseCardScreen(ui, audio, way, focus));
    return screen->load(assets_folder + "ui/choose_card.html") ? std::move(screen) : nullptr;
}

ChooseCardScreen::ChooseCardScreen(rkui_context* ui, Audio& audio, rules::Way& way,
                                   std::string_view focus)
    : Screen(ui, "choose_card"), audio_(&audio), way_(&way),
      first_focus_(focus.empty() ? "card-0" : focus) {
    bind("health", &way_->state().health);
    bind("most_health", &rules::most_health);
    bind("tokens", &way_->state().tokens);
    bind("has_chosen", &has_chosen_);

    rkui_list cards{};
    cards.user_data = this;
    cards.count = [](void* screen) {
        return static_cast<std::uint32_t>(
            static_cast<const ChooseCardScreen*>(screen)->way_->state().new_cards.size());
    };
    cards.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const auto& screen = *static_cast<const ChooseCardScreen*>(user_data);
        bind_card(item, screen.way_->state().new_cards.at(place));
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "chosen", screen.chosen_ == place);
    };
    bind("cards", cards);

    add_function(
        "press_card",
        [](void* screen, const rkui_call* call) {
            if (const std::optional<std::size_t> place = place_in(*call)) {
                static_cast<ChooseCardScreen*>(screen)->press_card(*place);
            }
        },
        this);
    add_function(
        "put_down",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<ChooseCardScreen*>(screen)->chosen_.reset();
        },
        this);
    add_function(
        "skip",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<ChooseCardScreen*>(screen)->skip();
        },
        this);
    add_function(
        "open_your_cards",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<ChooseCardScreen*>(screen)->choose(Choice::your_cards);
        },
        this);
}

void ChooseCardScreen::advance(float /*delta_time*/) {
    has_chosen_ = chosen_.has_value();
}

void ChooseCardScreen::press_card(std::size_t place) {
    if (choice() != Choice::none) {
        return;
    }
    if (chosen_ != place) {
        chosen_ = place;
        return;
    }
    if (way_->take_new_card(place)) {
        audio_->play("power");
        choose(Choice::go_on);
    }
}

void ChooseCardScreen::skip() {
    if (choice() == Choice::none && way_->skip_new_card()) {
        choose(Choice::go_on);
    }
}

} // namespace insert_beat::game
