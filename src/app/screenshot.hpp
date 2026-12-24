// A picture of the game with no window.
#pragma once

#include "app/options.hpp"

#include <SDL3/SDL_gpu.h>

namespace insert_beat::app {

// Draws the first screen and saves it to the PNG file in the options. Gives false when something
// fails.
[[nodiscard]] bool save_screenshot(SDL_GPUDevice* gpu, const Options& options);

} // namespace insert_beat::app
