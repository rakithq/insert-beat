#include "game/story_screen.hpp"

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> StoryScreen::create(rkui_context* ui, const std::string& assets_folder,
                                            const char* part) {
    std::unique_ptr<StoryScreen> screen(new StoryScreen(ui, part));
    return screen->load(assets_folder + "ui/story.html") ? std::move(screen) : nullptr;
}

StoryScreen::StoryScreen(rkui_context* ui, const char* part) : Screen(ui, "story") {
    bind("part", part);
    add_function(
        "go_on",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<StoryScreen*>(screen)->choose(Choice::after_story);
        },
        this);
}

} // namespace insert_beat::game
