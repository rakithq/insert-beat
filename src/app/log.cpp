#include "app/log.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>

#include <string>

namespace insert_beat::app {

void write_log(const std::string& line) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): SDL has no other log function.
    SDL_Log("%s", line.c_str());
}

bool fail(const std::string& problem) {
    write_log(problem + ": " + SDL_GetError());
    return false;
}

} // namespace insert_beat::app
