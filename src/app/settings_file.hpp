// The file that keeps the settings of the player.
#pragma once

#include "game/settings.hpp"

#include <optional>
#include <string>

namespace insert_beat::app {

// The file in the folder that the system gives the game for its data. Makes the
// folder. Empty: there is no such folder.
[[nodiscard]] std::string find_settings_file();

// Gives nothing when there is no file, or when it is damaged.
[[nodiscard]] std::optional<game::Settings> load_settings(const std::string& file);

// Gives false when it fails. Then the old file stays as it was, and
// SDL_GetError has the cause.
[[nodiscard]] bool save_settings(const std::string& file, const game::Settings& settings);

} // namespace insert_beat::app
