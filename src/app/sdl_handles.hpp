// Owners of the SDL and library objects of the program.
#pragma once

#include "rakit_audio_sdl3.h"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <memory>

namespace insert_beat::app {

struct Close {
    void operator()(SDL_Window* window) const noexcept { SDL_DestroyWindow(window); }
    void operator()(SDL_GPUDevice* device) const noexcept { SDL_DestroyGPUDevice(device); }
    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }
    void operator()(rkui_sdl3_gpu_renderer* renderer) const noexcept {
        rkui_sdl3_gpu_renderer_destroy(renderer);
    }
    void operator()(rkau_sdl3_device* device) const noexcept { rkau_sdl3_device_close(device); }
};

// The GPU must let go of the window before the window closes.
struct ReleaseWindow {
    SDL_GPUDevice* gpu;
    void operator()(SDL_Window* window) const noexcept {
        SDL_ReleaseWindowFromGPUDevice(gpu, window);
    }
};

using ClaimedWindow = std::unique_ptr<SDL_Window, ReleaseWindow>;
using Window = std::unique_ptr<SDL_Window, Close>;
using GpuDevice = std::unique_ptr<SDL_GPUDevice, Close>;
using Surface = std::unique_ptr<SDL_Surface, Close>;
using Renderer = std::unique_ptr<rkui_sdl3_gpu_renderer, Close>;
using AudioDevice = std::unique_ptr<rkau_sdl3_device, Close>;

} // namespace insert_beat::app
