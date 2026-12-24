// The command line of the game.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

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
};

// Reads the arguments after the program name. Gives nothing when they are not
// valid.
[[nodiscard]] std::optional<Options> read_options(std::span<const char* const> arguments);

// Tells if the game reads and saves the settings of the player. A script does
// not: it gets the same screens on each computer.
[[nodiscard]] bool keeps_settings(const Options& options) noexcept;

} // namespace insert_beat::app
