#include "game/title_screen.hpp"

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> TitleScreen::create(rkui_context* ui, const std::string& assets_folder,
                                            int best_score) {
    std::unique_ptr<TitleScreen> screen(new TitleScreen(ui, best_score));
    return screen->load(assets_folder + "ui/title.html") ? std::move(screen) : nullptr;
}

TitleScreen::TitleScreen(rkui_context* ui, int best_score)
    : Screen(ui, "title"), best_score_(best_score) {
    bind("best_score", &best_score_);
    add_function(
        "play",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<TitleScreen*>(screen)->choose(Choice::new_game);
        },
        this);
    add_function(
        "open_settings",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<TitleScreen*>(screen)->choose(Choice::settings);
        },
        this);
    add_function(
        "quit",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<TitleScreen*>(screen)->choose(Choice::quit);
        },
        this);
}

} // namespace insert_beat::game
