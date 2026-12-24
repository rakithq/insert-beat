// The command line of the game.
#pragma once

#include <optional>
#include <span>
#include <string>

namespace insert_beat::app {

struct Options {
    // Stop after this number of frames. 0: run until the player quits.
    int frames = 0;
    // Save a picture of the title screen to this PNG file, with no window.
    std::string screenshot;
};

// Reads the arguments after the program name. Gives nothing when they are not
// valid.
[[nodiscard]] std::optional<Options> read_options(std::span<const char* const> arguments);

} // namespace insert_beat::app
