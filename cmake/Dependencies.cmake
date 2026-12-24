# SDL3, Rakit UI and Rakit Audio. The two Rakit libraries are fixed releases:
# CMake checks the SHA-256 of each archive. SYSTEM: the warnings of the game do
# not apply to their headers.
include(FetchContent)

# 3.4 is the first version with SDL_SavePNG.
find_package(SDL3 3.4 REQUIRED CONFIG COMPONENTS SDL3)

# RAKIT_UI_BUILD_SAMPLES also adds the SDL3 GPU backend, which the game needs.
# EXCLUDE_FROM_ALL keeps the samples themselves out of the build.
set(RAKIT_UI_BUILD_SAMPLES ON)
FetchContent_Declare(rakit_ui
    URL https://github.com/rakithq/rakit-ui/archive/refs/tags/v0.5.0.tar.gz
    URL_HASH SHA256=ba0948d7d98d9d361cd7aeda041c15c6c2a14b47f16c0b849479cac74f6b0542
    EXCLUDE_FROM_ALL SYSTEM)

set(RAKIT_AUDIO_BUILD_SDL3 ON)
FetchContent_Declare(rakit_audio
    URL https://github.com/rakithq/rakit-audio/archive/refs/tags/v0.4.0.tar.gz
    URL_HASH SHA256=2e5514a10a395dcbade0611a3461017ccbb48161ad752b2370bf6754197da491
    EXCLUDE_FROM_ALL SYSTEM)

FetchContent_MakeAvailable(rakit_ui rakit_audio)
