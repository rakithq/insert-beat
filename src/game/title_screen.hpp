// The first screen: Play, Settings and Quit.
#pragma once

#include "game/screen.hpp"
#include "rakit_ui.h"

#include <cstdint>
#include <memory>
#include <string>

namespace insert_beat::game {

class TitleScreen final : public Screen {
  public:
    // `best_score` is 0 when there is none. Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen>
    create(rkui_context* ui, const std::string& assets_folder, int best_score);

  private:
    TitleScreen(rkui_context* ui, int best_score);

    [[nodiscard]] std::string focus_target() const override { return "play"; }

    std::int32_t best_score_;
};

} // namespace insert_beat::game
