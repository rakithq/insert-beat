// The files that keep the settings and the best score of the player.
#pragma once

#include "game/settings.hpp"

#include <optional>
#include <string>

namespace insert_beat::app {

struct PlayerFiles {
    std::string settings;
    // Not in the file of the settings: with no settings, the game starts with the sound
    // delay test, also when there is a best score.
    std::string best_score;
};

// The files in the folder that the system gives the game for its data. Makes the
// folder. Nothing: there is no such folder.
[[nodiscard]] std::optional<PlayerFiles> find_player_files();

// Gives nothing when there is no file, or when it is damaged.
[[nodiscard]] std::optional<game::Settings> load_settings(const std::string& file);

// Gives 0 when there is no file, or when it is damaged.
[[nodiscard]] int load_best_score(const std::string& file);

// These give false when they fail. Then the old file stays as it was, and
// SDL_GetError has the cause.
[[nodiscard]] bool save_settings(const std::string& file, const game::Settings& settings);
[[nodiscard]] bool save_best_score(const std::string& file, int score);

} // namespace insert_beat::app
