#include "app/frame.hpp"

#include "app/log.hpp"
#include "app/options.hpp"
#include "app/player_files.hpp"
#include "game/game.hpp"
#include "game/settings.hpp"
#include "rakit_audio.h"
#include "rakit_audio_sdl3.h"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::app {

namespace {

// SDL starts its random numbers from the clock.
Uint64 random_seed() {
    constexpr Uint32 half = 32;
    const Uint64 high = SDL_rand_bits();
    return (high << half) | SDL_rand_bits();
}

// Gives the game the settings and the best score of the last start, and a place to save
// them.
void set_up_player_files(game::GameOptions& game_options, const Options& options) {
    if (!keeps_settings(options)) {
        game_options.settings = game::Settings{};
        return;
    }
    const std::optional<PlayerFiles> files = find_player_files();
    if (!files) {
        fail("cannot find the folder of the settings");
        return;
    }
    game_options.settings = load_settings(files->settings);
    game_options.best_score = load_best_score(files->best_score);
    game_options.save_settings = [file = files->settings](const game::Settings& settings) {
        if (!save_settings(file, settings)) {
            fail("cannot save the settings");
        }
    };
    if (keeps_best_score(options)) {
        game_options.save_best_score = [file = files->best_score](int score) {
            if (!save_best_score(file, score)) {
                fail("cannot save the best score");
            }
        };
    }
}

} // namespace

std::unique_ptr<game::Game> create_game(rkui_sdl3_gpu_renderer* renderer, Uint32 sample_rate,
                                        Uint32 channel_count, const Options& options) {
    const char* const folder = SDL_GetBasePath();
    if (folder == nullptr) {
        fail("cannot find the folder of the game");
        return nullptr;
    }
    game::GameOptions game_options;
    game_options.assets_folder = std::string(folder) + "assets/";
    game_options.sample_rate = sample_rate;
    game_options.channel_count = channel_count;
    game_options.first_screen = options.first_screen;
    game_options.seed = options.seed.value_or(random_seed());
    if (!options.pack.empty()) {
        game_options.pack = options.pack;
        game_options.pack_order = options.pack_order;
    }
    game_options.enemy = options.enemy;
    game_options.log = [](std::string_view problem) { write_log(std::string(problem)); };
    set_up_player_files(game_options, options);
    // SDL gives each event a time of this clock.
    if (rkau_sdl3_get_clock(&game_options.clock) != RKAU_OK) {
        fail("cannot get the clock of the audio");
        return nullptr;
    }
    if (rkui_sdl3_gpu_renderer_get_texture_interface(renderer, &game_options.textures) != RKUI_OK) {
        fail("cannot get the textures of the renderer");
        return nullptr;
    }
    return game::Game::create(std::move(game_options));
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
