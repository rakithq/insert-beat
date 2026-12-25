#include "app/log.hpp"
#include "app/options.hpp"
#include "app/screenshot.hpp"
#include "app/sdl_handles.hpp"
#include "app/window.hpp"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_main.h> // IWYU pragma: keep, it gives Windows its entry point.

#include <cstddef>
#include <expected>
#include <span>
#include <string>

namespace {

using namespace insert_beat::app;

bool run(const Options& options) {
    // The GPU device needs the video part of SDL, also with no window.
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return fail("cannot start SDL");
    }
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the macro is from SDL3.
    const GpuDevice gpu(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr));
    if (gpu == nullptr) {
        return fail("cannot start the GPU (the game needs a driver for Vulkan)");
    }
    return options.screenshot.empty() ? run_window(gpu.get(), options)
                                      : save_screenshot(gpu.get(), options);
}

} // namespace

int main(int argc, char* argv[]) {
    const std::span<const char* const> arguments(argv, static_cast<std::size_t>(argc));
    const std::expected<Options, std::string> options =
        read_options(arguments.empty() ? arguments : arguments.subspan(1));
    if (!options) {
        write_log("usage: insert-beat [--fight] [--enemy NAME] [--screen NAME] [--seed NUMBER] "
                  "[--cards NAME,NAME,... | all] [--frames NUMBER | --screenshot FILE.png]");
        if (!options.error().empty()) {
            write_log(options.error());
        }
        return 2;
    }
    const bool ok = run(*options);
    // The two options are for scripts, and a script cannot close a message box.
    if (!ok && options->frames == 0 && options->screenshot.empty()) {
        show_last_line();
    }
    SDL_Quit();
    return ok ? 0 : 1;
}
