// A few lines of the story, before a fight and after the last one.
#pragma once

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>

namespace insert_beat::game {

class StoryScreen final : public Screen {
  public:
    // `part` is a name in the language file, for example "claw_machine", and it must exist
    // as long as the screen. Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen>
    create(rkui_context* ui, const std::string& assets_folder, const char* part);

  private:
    StoryScreen(rkui_context* ui, const char* part);

    [[nodiscard]] std::string focus_target() const override { return "go-on"; }
};

} // namespace insert_beat::game
