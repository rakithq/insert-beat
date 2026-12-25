#include "app/player_files.hpp"

#include "game/best_score.hpp"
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

// Gives nothing when there is no file, or when it cannot come from the game.
std::optional<std::string> read_file(const std::string& file) {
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
    return text;
}

bool write_file(const std::string& file, const std::string& text) {
    // A game that stops in the middle of this leaves the old file.
    const std::string new_file = file + ".new";
    File stream(SDL_IOFromFile(new_file.c_str(), "wb"));
    // The text must be on the disk before the file gets its name. If not, a
    // computer that stops now can leave an empty file.
    const bool written = stream != nullptr &&
                         SDL_WriteIO(stream.get(), text.data(), text.size()) == text.size() &&
                         SDL_FlushIO(stream.get());
    // Closing the file can fail too.
    return written && SDL_CloseIO(stream.release()) &&
           SDL_RenamePath(new_file.c_str(), file.c_str());
}

} // namespace

std::optional<PlayerFiles> find_player_files() {
    const std::unique_ptr<char, void (*)(void*)> folder(SDL_GetPrefPath("Rakit", "Insert Beat"),
                                                        SDL_free);
    if (folder == nullptr) {
        return std::nullopt;
    }
    const std::string path = folder.get();
    return PlayerFiles{.settings = path + "settings.txt", .best_score = path + "best_score.txt"};
}

std::optional<game::Settings> load_settings(const std::string& file) {
    const std::optional<std::string> text = read_file(file);
    return text ? game::read_settings(*text) : std::nullopt;
}

int load_best_score(const std::string& file) {
    return game::read_best_score(read_file(file).value_or(std::string()));
}

bool save_settings(const std::string& file, const game::Settings& settings) {
    return write_file(file, game::write_settings(settings));
}

bool save_best_score(const std::string& file, int score) {
    return write_file(file, game::write_best_score(score));
}

} // namespace insert_beat::app
