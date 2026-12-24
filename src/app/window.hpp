// The game in a window.
#pragma once

#include "app/options.hpp"

#include <SDL3/SDL_gpu.h>

namespace insert_beat::app {

// Runs the game until the player quits, or for the number of frames in the
// options. Gives false when something fails.
[[nodiscard]] bool run_window(SDL_GPUDevice* gpu, const Options& options);

} // namespace insert_beat::app
