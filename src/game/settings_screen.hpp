// The settings: the sound delay and the beat level.
#pragma once

#include "game/screen.hpp"
#include "game/settings.hpp"
#include "rakit_ui.h"

#include <cstdint>
#include <memory>
#include <string>

namespace insert_beat::game {

class SettingsScreen final : public Screen {
  public:
    // Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui,
                                                        const std::string& assets_folder,
                                                        const Settings& settings,
                                                        ChangeSettings change);

  private:
    SettingsScreen(rkui_context* ui, const Settings& settings, ChangeSettings change);

    [[nodiscard]] std::string focus_target() const override;

    void choose_level(BeatLevel level);
    void show() noexcept;

    Settings settings_;
    ChangeSettings change_;

    // Values for the HTML that come from the settings.
    std::int32_t correction_ = 0;
    bool normal_ = false;
    bool wide_ = false;
    bool always_ = false;
};

} // namespace insert_beat::game
