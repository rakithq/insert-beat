#include "game/end_screen.hpp"

#include "game/card_view.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/score.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace insert_beat::game {

namespace {

// The end of a name in the language file and of an id.
const char* name_of(rules::ScorePart part) noexcept {
    switch (part) {
    case rules::ScorePart::enemies:
        return "enemies";
    case rules::ScorePart::cards_on_beat:
        return "cards_on_beat";
    case rules::ScorePart::overdrives:
        return "overdrives";
    case rules::ScorePart::health:
        return "health";
    case rules::ScorePart::continues:
        return "continues";
    }
    return "";
}

} // namespace

std::unique_ptr<Screen> EndScreen::create(rkui_context* ui, const std::string& assets_folder,
                                          const rules::Score& score, Best best) {
    std::unique_ptr<EndScreen> screen(new EndScreen(ui, score, best));
    return screen->load(assets_folder + "ui/end.html") ? std::move(screen) : nullptr;
}

EndScreen::EndScreen(rkui_context* ui, const rules::Score& score, Best best)
    : Screen(ui, "end"), score_(score), total_(score.total()), best_score_(best.score),
      new_best_(best.is_new) {
    bind("total", &total_);
    bind("best_score", &best_score_);
    bind("new_best", &new_best_);

    rkui_list parts{};
    parts.user_data = this;
    parts.count = [](void* /*screen*/) {
        return static_cast<std::uint32_t>(rules::score_parts.size());
    };
    parts.bind_item = [](void* screen, std::uint32_t place, rkui_item* item) {
        const rules::Score& of_game = static_cast<const EndScreen*>(screen)->score_;
        const rules::ScorePart part = rules::score_parts.at(place);
        bind_value(item, "name", name_of(part));
        bind_value(item, "count", of_game.count(part));
        bind_value(item, "each", rules::points_for_one(part));
        bind_value(item, "points", of_game.points(part));
    };
    bind("parts", parts);

    add_function(
        "play_again",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<EndScreen*>(screen)->choose(Choice::new_game);
        },
        this);
    add_function(
        "to_title",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<EndScreen*>(screen)->choose(Choice::title);
        },
        this);
}

} // namespace insert_beat::game
