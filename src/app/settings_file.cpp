#include "app/settings_file.hpp"

#include "game/settings.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace insert_beat::app {

namespace {

struct CloseFile {
    void operator()(SDL_IOStream* stream) const noexcept { SDL_CloseIO(stream); }
};
using File = std::unique_ptr<SDL_IOStream, CloseFile>;

bool write_file(const std::string& file, const std::string& text) {
    File stream(SDL_IOFromFile(file.c_str(), "wb"));
    // The text must be on the disk before the file gets its name. If not, a
    // computer that stops now can leave an empty file.
    const bool written = stream != nullptr &&
                         SDL_WriteIO(stream.get(), text.data(), text.size()) == text.size() &&
                         SDL_FlushIO(stream.get());
    // Closing the file can fail too.
    return written && SDL_CloseIO(stream.release());
}

} // namespace

std::string find_settings_file() {
    const std::unique_ptr<char, void (*)(void*)> folder(SDL_GetPrefPath("Rakit", "Insert Beat"),
                                                        SDL_free);
    return folder == nullptr ? std::string() : std::string(folder.get()) + "settings.txt";
}

std::optional<game::Settings> load_settings(const std::string& file) {
    const std::string older_problem = SDL_GetError();
    const File stream(SDL_IOFromFile(file.c_str(), "rb"));
    if (stream == nullptr) {
        // The first start has no file. That is no problem, so it must not hide the
        // cause of a real one.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): SDL has no other function.
        SDL_SetError("%s", older_problem.c_str());
        return std::nullopt;
    }
    // The game writes less than 100 bytes. Do not read a large file, which comes
    // from something else.
    constexpr Sint64 most_bytes = 65536;
    const Sint64 size = SDL_GetIOSize(stream.get());
    if (size <= 0 || size > most_bytes) {
        return std::nullopt;
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    if (SDL_ReadIO(stream.get(), text.data(), text.size()) != text.size()) {
        return std::nullopt;
    }
    return game::read_settings(text);
}

bool save_settings(const std::string& file, const game::Settings& settings) {
    // A game that stops in the middle of this leaves the old file.
    const std::string new_file = file + ".new";
    return write_file(new_file, game::write_settings(settings)) &&
           SDL_RenamePath(new_file.c_str(), file.c_str());
}

} // namespace insert_beat::app
