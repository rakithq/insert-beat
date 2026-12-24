#include "app/screenshot.hpp"

#include "app/frame.hpp"
#include "app/log.hpp"
#include "app/options.hpp"
#include "app/sdl_handles.hpp"
#include "game/game.hpp"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>

#include <memory>
#include <string>

namespace insert_beat::app {

namespace {

constexpr Uint32 width = 1280;
constexpr Uint32 height = 720;
constexpr Uint32 bytes_per_pixel = 4;
constexpr SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

// The texture of the picture and the memory to read it back.
class Picture {
  public:
    explicit Picture(SDL_GPUDevice* gpu) : gpu_(gpu) {
        SDL_GPUTextureCreateInfo texture{};
        texture.type = SDL_GPU_TEXTURETYPE_2D;
        texture.format = format;
        // NOLINTNEXTLINE(bugprone-signed-bitwise): the macro is from SDL3.
        texture.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        texture.width = width;
        texture.height = height;
        texture.layer_count_or_depth = 1;
        texture.num_levels = 1;
        texture_ = SDL_CreateGPUTexture(gpu, &texture);
        SDL_GPUTransferBufferCreateInfo memory{};
        memory.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        memory.size = width * height * bytes_per_pixel;
        memory_ = SDL_CreateGPUTransferBuffer(gpu, &memory);
    }
    ~Picture() {
        SDL_ReleaseGPUTransferBuffer(gpu_, memory_);
        SDL_ReleaseGPUTexture(gpu_, texture_);
    }
    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;
    Picture(Picture&&) = delete;
    Picture& operator=(Picture&&) = delete;

    [[nodiscard]] bool valid() const noexcept { return texture_ != nullptr && memory_ != nullptr; }
    [[nodiscard]] SDL_GPUTexture* texture() const noexcept { return texture_; }

    // Records the copy of the texture to the memory.
    void read_back(SDL_GPUCommandBuffer* commands) const {
        SDL_GPUTextureRegion from{};
        from.texture = texture_;
        from.w = width;
        from.h = height;
        from.d = 1;
        SDL_GPUTextureTransferInfo to{};
        to.transfer_buffer = memory_;
        SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
        SDL_DownloadFromGPUTexture(pass, &from, &to);
        SDL_EndGPUCopyPass(pass);
    }

    // Saves the memory after the GPU did the copy.
    [[nodiscard]] bool save(const std::string& file) const {
        void* const pixels = SDL_MapGPUTransferBuffer(gpu_, memory_, false);
        if (pixels == nullptr) {
            return false;
        }
        const Surface surface(SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels,
                                                    width * bytes_per_pixel));
        const bool saved = surface != nullptr && SDL_SavePNG(surface.get(), file.c_str());
        SDL_UnmapGPUTransferBuffer(gpu_, memory_);
        return saved;
    }

  private:
    SDL_GPUDevice* gpu_;
    SDL_GPUTexture* texture_ = nullptr;
    SDL_GPUTransferBuffer* memory_ = nullptr;
};

} // namespace

bool save_screenshot(SDL_GPUDevice* gpu, const Options& options) {
    const Picture picture(gpu);
    rkui_sdl3_gpu_renderer* made = nullptr;
    if (!picture.valid() || rkui_sdl3_gpu_renderer_create(gpu, format, &made) != RKUI_OK) {
        return fail("cannot make the picture");
    }
    const Renderer renderer(made);
    const std::unique_ptr<game::Game> game =
        create_game(made, game::default_sample_rate, game::default_channel_count, options);
    if (game == nullptr ||
        !game->update(static_cast<float>(width), static_cast<float>(height), 0.0F)) {
        return false;
    }

    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu);
    if (commands == nullptr) {
        return fail("cannot start a frame");
    }
    if (!draw(*game, made, commands, picture.texture(), width, height)) {
        SDL_CancelGPUCommandBuffer(commands);
        return false;
    }
    picture.read_back(commands);
    SDL_GPUFence* const fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence == nullptr) {
        return fail("cannot draw the picture");
    }
    const bool done = SDL_WaitForGPUFences(gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(gpu, fence);
    return (done && picture.save(options.screenshot)) || fail("cannot save the picture");
}

} // namespace insert_beat::app
