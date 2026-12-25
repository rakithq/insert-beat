// The command line of the game.
#pragma once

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
    // Start with a fight in place of the title screen.
    bool fight = false;
    // The seed of the first fight. Nothing: each start of the game has other
    // fights.
    std::optional<std::uint64_t> seed;
    // The cards of the player in each fight. Empty: the pack of a new game.
    std::vector<rules::PackRow> pack;
    rules::PackOrder pack_order = rules::PackOrder::mixed;
    // The enemy in each fight.
    rules::Enemy enemy = rules::enemies::claw_machine;
};

// Reads the arguments after the program name. When they are not valid, gives a
// text that tells what is wrong. The text is empty when the list of the options
// tells enough.
[[nodiscard]] std::expected<Options, std::string>
read_options(std::span<const char* const> arguments);

// Tells if the game reads and saves the settings of the player. A script does
// not: it gets the same screens on each computer.
[[nodiscard]] bool keeps_settings(const Options& options) noexcept;

} // namespace insert_beat::app
