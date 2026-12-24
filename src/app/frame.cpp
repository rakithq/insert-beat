#include "app/frame.hpp"

#include "app/log.hpp"
#include "game/game.hpp"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::app {

std::unique_ptr<game::Game> create_game(rkui_sdl3_gpu_renderer* renderer, Uint32 sample_rate,
                                        Uint32 channel_count) {
    const char* const folder = SDL_GetBasePath();
    if (folder == nullptr) {
        fail("cannot find the folder of the game");
        return nullptr;
    }
    game::GameOptions options;
    options.assets_folder = std::string(folder) + "assets/";
    options.sample_rate = sample_rate;
    options.channel_count = channel_count;
    options.log = [](std::string_view problem) { write_log(std::string(problem)); };
    if (rkui_sdl3_gpu_renderer_get_texture_interface(renderer, &options.textures) != RKUI_OK) {
        fail("cannot get the textures of the renderer");
        return nullptr;
    }
    return game::Game::create(std::move(options));
}

bool draw(const game::Game& game, rkui_sdl3_gpu_renderer* renderer, SDL_GPUCommandBuffer* commands,
          SDL_GPUTexture* target, Uint32 width, Uint32 height) {
    rkui_draw_list list{};
    list.struct_size = sizeof(list);
    if (rkui_render(game.ui(), &list) != RKUI_OK ||
        rkui_sdl3_gpu_renderer_upload(renderer, commands, &list) != RKUI_OK) {
        return fail("cannot make the picture of the UI");
    }
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.clear_color = {.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &color, 1, nullptr);
    const rkui_result drawn = rkui_sdl3_gpu_renderer_draw(renderer, commands, pass, width, height);
    SDL_EndGPURenderPass(pass);
    return drawn == RKUI_OK || fail("cannot draw the UI");
}

} // namespace insert_beat::app
