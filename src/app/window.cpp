#include "app/window.hpp"

#include "app/frame.hpp"
#include "app/input.hpp"
#include "app/log.hpp"
#include "app/options.hpp"
#include "app/sdl_handles.hpp"
#include "game/game.hpp"
#include "rakit_audio.h"
#include "rakit_audio_sdl3.h"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <format>
#include <memory>

namespace insert_beat::app {

namespace {

// Tells the game how long the sound takes to the player. So the beat of the game
// is the one that the player hears.
void set_device_delay(const game::Game& game, const rkau_sdl3_device* audio) {
    float seconds = 0.0F;
    if (audio != nullptr && rkau_sdl3_device_get_delay(audio, &seconds) == RKAU_OK) {
        game.set_device_delay(seconds);
    }
}

// Tells the game how long a frame takes to the player: one frame until the GPU
// shows it, and one more in the system that puts all windows together. So the
// marks of the beat are at the right place when the player sees them.
void set_picture_delay(const game::Game& game, SDL_Window* window) {
    constexpr float usual_rate = 60.0F;
    constexpr float frames = 2.0F;
    const SDL_DisplayMode* const mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    const bool known = mode != nullptr && mode->refresh_rate > 0.0F;
    game.set_picture_delay(frames / (known ? mode->refresh_rate : usual_rate));
}

// Reads all events of the frame. Gives false when the window closes.
bool handle_events(SDL_Window* window, const game::Game& game, const rkau_sdl3_device* audio) {
    bool open = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        // When the window loses the keyboard, SDL releases each key that is
        // down. That is no click of the player.
        if (event.type == SDL_EVENT_KEY_UP && SDL_GetKeyboardFocus() == nullptr) {
            cancel_press(game.ui());
        }
        send_event(game, event, SDL_GetWindowPixelDensity(window));
        if (event.type == SDL_EVENT_QUIT) {
            open = false;
        } else if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            // SDL gives the events of a gamepad only while it is open. SDL_Quit
            // closes it.
            if (SDL_OpenGamepad(event.gdevice.which) == nullptr) {
                fail("cannot open the gamepad");
            }
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            SDL_CloseGamepad(SDL_GetGamepadFromID(event.gdevice.which));
        } else if (event.type == SDL_EVENT_AUDIO_DEVICE_ADDED ||
                   event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED ||
                   event.type == SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED) {
            // The sound can come from another device now.
            set_device_delay(game, audio);
        } else if (event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED) {
            set_picture_delay(game, window);
        }
    }
    return open;
}

enum class Frame : std::uint8_t { drawn, hidden, failed };

Frame show_frame(SDL_GPUDevice* gpu, SDL_Window* window, rkui_sdl3_gpu_renderer* renderer,
                 game::Game& game, float delta_time) {
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu);
    if (commands == nullptr) {
        fail("cannot start a frame");
        return Frame::failed;
    }
    SDL_GPUTexture* target = nullptr;
    Uint32 width = 0;
    Uint32 height = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &target, &width, &height)) {
        fail("cannot get the picture of the window");
        SDL_CancelGPUCommandBuffer(commands);
        return Frame::failed;
    }
    // A hidden or minimized window has no picture.
    Frame result = Frame::hidden;
    if (target != nullptr) {
        const bool drawn =
            game.update(static_cast<float>(width), static_cast<float>(height), delta_time) &&
            draw(game, renderer, commands, target, width, height);
        result = drawn ? Frame::drawn : Frame::failed;
    }
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        fail("cannot show the frame");
        return Frame::failed;
    }
    return result;
}

// Opens the default audio device for the game. A computer with no audio device
// gets the game with no sound.
AudioDevice open_audio(const game::Game& game, Uint32 sample_rate, Uint32 channel_count) {
    rkau_sdl3_device* device = nullptr;
    if (rkau_sdl3_device_open(game.audio(), sample_rate, channel_count, &device) != RKAU_OK) {
        fail("the game has no sound");
    } else {
        // There is a device, also when it does not tell its delay.
        game.set_device_delay(0.0F);
        set_device_delay(game, device);
    }
    return AudioDevice(device);
}

} // namespace

bool run_window(SDL_GPUDevice* gpu, const Options& options) {
    constexpr int width = 1280;
    constexpr int height = 720;
    const Window window(SDL_CreateWindow("Insert Beat", width, height,
                                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
    if (window == nullptr || !SDL_SetWindowMinimumSize(window.get(), width / 2, height / 2) ||
        !SDL_ClaimWindowForGPUDevice(gpu, window.get())) {
        return fail("cannot open the window");
    }
    const ClaimedWindow claimed(window.get(), ReleaseWindow{gpu});
    // With fewer frames that wait for the GPU, the player sees each one sooner.
    if (!SDL_SetGPUAllowedFramesInFlight(gpu, 1)) {
        return fail("cannot set up the frames");
    }
    rkui_sdl3_gpu_renderer* made = nullptr;
    if (rkui_sdl3_gpu_renderer_create(gpu, SDL_GetGPUSwapchainTextureFormat(gpu, window.get()),
                                      &made) != RKUI_OK) {
        return fail("cannot make the renderer");
    }
    const Renderer renderer(made);

    Uint32 sample_rate = 0;
    Uint32 channel_count = 0;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) ||
        rkau_sdl3_get_default_format(&sample_rate, &channel_count) != RKAU_OK) {
        sample_rate = game::default_sample_rate;
        channel_count = game::default_channel_count;
    }
    const std::unique_ptr<game::Game> game = create_game(made, sample_rate, channel_count, options);
    if (game == nullptr) {
        return false;
    }
    const AudioDevice audio = open_audio(*game, sample_rate, channel_count);
    set_picture_delay(*game, window.get());

    constexpr Uint32 hidden_delay = 16;
    int drawn = 0;
    Uint64 last = SDL_GetTicksNS();
    while (handle_events(window.get(), *game, audio.get()) && !game->wants_quit() &&
           (options.frames == 0 || drawn < options.frames)) {
        const Uint64 now = SDL_GetTicksNS();
        const float delta_time =
            static_cast<float>(now - last) / static_cast<float>(SDL_NS_PER_SECOND);
        last = now;
        switch (show_frame(gpu, window.get(), made, *game, delta_time)) {
        case Frame::drawn:
            ++drawn;
            break;
        case Frame::hidden:
            // Nothing waits for the screen now, so do not use the full CPU.
            SDL_Delay(hidden_delay);
            break;
        case Frame::failed:
            return false;
        }
    }
    if (options.frames != 0) {
        write_log(std::format("drew {} frames with {}", drawn, SDL_GetGPUDeviceDriver(gpu)));
    }
    return true;
}

} // namespace insert_beat::app
