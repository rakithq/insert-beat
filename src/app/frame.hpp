// What the window and the screenshot have in common.
#pragma once

#include "game/game.hpp"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>

#include <memory>

namespace insert_beat::app {

// Loads the game with its textures on the GPU. Gives null when that fails.
[[nodiscard]] std::unique_ptr<game::Game> create_game(rkui_sdl3_gpu_renderer* renderer,
                                                      Uint32 sample_rate, Uint32 channel_count);

// Records the drawing of the last update into the command buffer. `width` and
// `height` are the size of `target` in pixels.
[[nodiscard]] bool draw(const game::Game& game, rkui_sdl3_gpu_renderer* renderer,
                        SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, Uint32 width,
                        Uint32 height);

} // namespace insert_beat::app
