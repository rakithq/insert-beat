// The game in a window.
#pragma once

#include <SDL3/SDL_gpu.h>

namespace insert_beat::app {

// Runs the game until the player quits, or for `frames` frames when `frames` is
// not 0. Gives false when something fails.
[[nodiscard]] bool run_window(SDL_GPUDevice* gpu, int frames);

} // namespace insert_beat::app
