// The first screen: Play, Settings and Quit.
#pragma once

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>

namespace insert_beat::game {

class TitleScreen final : public Screen {
  public:
    // Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui,
                                                        const std::string& assets_folder);

  private:
    explicit TitleScreen(rkui_context* ui);

    [[nodiscard]] std::string focus_target() const override { return "play"; }

    // The player chose a part of the game that does not exist yet.
    bool not_ready_ = false;
};

} // namespace insert_beat::game
