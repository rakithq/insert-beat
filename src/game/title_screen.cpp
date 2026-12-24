#include "game/title_screen.hpp"

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> TitleScreen::create(rkui_context* ui, const std::string& assets_folder) {
    std::unique_ptr<TitleScreen> screen(new TitleScreen(ui));
    return screen->load(assets_folder + "ui/title.html") ? std::move(screen) : nullptr;
}

TitleScreen::TitleScreen(rkui_context* ui) : Screen(ui, "title") {
    bind("not_ready", &not_ready_);
    add_function(
        "play",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<TitleScreen*>(screen)->choose(Choice::fight);
        },
        this);
    add_function(
        "show_not_ready",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<TitleScreen*>(screen)->not_ready_ = true;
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
