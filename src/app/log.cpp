#include "app/log.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_messagebox.h>

#include <string>

namespace insert_beat::app {

namespace {

std::string& last_line() {
    static std::string line;
    return line;
}

} // namespace

void write_log(const std::string& line) {
    last_line() = line;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): SDL has no other log function.
    SDL_Log("%s", line.c_str());
}

void show_last_line() {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Insert Beat", last_line().c_str(), nullptr);
}

bool fail(const std::string& problem) {
    write_log(problem + ": " + SDL_GetError());
    return false;
}

} // namespace insert_beat::app
