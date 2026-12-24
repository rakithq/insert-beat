// A picture of the game with no window.
#pragma once

#include <SDL3/SDL_gpu.h>

#include <string>

namespace insert_beat::app {

// Draws the title screen and saves it to a PNG file. Gives false when something
// fails.
[[nodiscard]] bool save_screenshot(SDL_GPUDevice* gpu, const std::string& file);

} // namespace insert_beat::app
