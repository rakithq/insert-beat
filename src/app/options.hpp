// The command line of the game.
#pragma once

#include "game/game.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace insert_beat::app {

struct Options {
    // Stop after this number of frames. 0: run until the player quits.
    int frames = 0;
    // Save a picture of the first screen to this PNG file, with no window.
    std::string screenshot;
    // The title screen, or where --fight or --screen starts.
    game::FirstScreen first_screen = game::FirstScreen::title;
    // The seed of the first game. Nothing: each start of the program has other games.
    std::optional<std::uint64_t> seed;
    // The cards of the player at the start of each game. Empty: the start pack.
    std::vector<rules::PackRow> pack;
    rules::PackOrder pack_order = rules::PackOrder::mixed;
    // The enemy in each fight. Nothing: a game is the way through all three fights.
    std::optional<rules::Enemy> enemy;
};

// Reads the arguments after the program name. When they are not valid, gives a
// text that tells what is wrong. The text is empty when the list of the options
// tells enough.
[[nodiscard]] std::expected<Options, std::string>
read_options(std::span<const char* const> arguments);

// Tells if the game reads and saves the settings of the player. A script does
// not: it gets the same screens on each computer.
[[nodiscard]] bool keeps_settings(const Options& options) noexcept;

// Tells if the game saves a new best score. Other cards or a start in the middle of a
// game would make it easy to get one.
[[nodiscard]] bool keeps_best_score(const Options& options) noexcept;

} // namespace insert_beat::app
