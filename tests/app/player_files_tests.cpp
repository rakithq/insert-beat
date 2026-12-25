#include "app/player_files.hpp"
#include "game/settings.hpp"
#include "rakit_test.hpp"

#include <SDL3/SDL_error.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <string_view>

using insert_beat::app::load_best_score;
using insert_beat::app::load_settings;
using insert_beat::app::save_best_score;
using insert_beat::app::save_settings;
using insert_beat::game::BeatLevel;
using insert_beat::game::Settings;

namespace {

namespace fs = std::filesystem;

// An empty folder for one test. Its name has letters that are not in ASCII, as
// the name of a player can have.
fs::path make_folder(std::string_view name) {
    fs::path folder = fs::path(INSERT_BEAT_TEST_FILES) / name / u8"Zoë 音";
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

// SDL takes each path as UTF-8.
std::string utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

void write(const fs::path& file, std::string_view content) {
    std::ofstream(file, std::ios::binary) << content;
}

} // namespace

TEST_CASE("settings come back from their file, also after a second save") {
    const fs::path file = make_folder("save") / "settings.txt";
    CHECK(!load_settings(utf8(file)));
    const Settings first{.delay_correction = 215, .beat_level = BeatLevel::always};
    CHECK(save_settings(utf8(file), first));
    CHECK(load_settings(utf8(file)) == first);
    const Settings second{.delay_correction = -40, .beat_level = BeatLevel::wide};
    CHECK(save_settings(utf8(file), second));
    CHECK(load_settings(utf8(file)) == second);
    // It leaves no other file.
    CHECK(std::distance(fs::directory_iterator(file.parent_path()), fs::directory_iterator()) == 1);
}

// The first start has no file. The program writes the last error of SDL to the
// log, for example why there is no sound.
TEST_CASE("a settings file that is not there does not hide an older error of SDL") {
    const fs::path file = make_folder("no-file") / "settings.txt";
    SDL_SetError("the cause");
    CHECK(!load_settings(utf8(file)));
    CHECK(std::string_view(SDL_GetError()) == "the cause");
}

TEST_CASE("a damaged or a very large settings file gives nothing, and a save repairs it") {
    const fs::path file = make_folder("damaged") / "settings.txt";
    const std::string good = "delay_correction_ms = 5\nbeat_level = wide\n";
    for (const std::string& content : {
             std::string(),
             good.substr(0, 20),
             std::string(1000, '\0'),
             good + std::string(std::size_t{1} << 20U, '\n'),
         }) {
        write(file, content);
        CHECK(!load_settings(utf8(file)));
        CHECK(save_settings(utf8(file), {}));
        CHECK(load_settings(utf8(file)) == Settings{});
    }
}

TEST_CASE("a save that fails keeps the old settings") {
    const fs::path folder = make_folder("fails");
    const fs::path file = folder / "settings.txt";
    const Settings old{.delay_correction = 7};
    REQUIRE(save_settings(utf8(file), old));
    // The new file cannot be made where a folder has its name.
    fs::create_directories(folder / "settings.txt.new" / "in the way");
    CHECK(!save_settings(utf8(file), {.delay_correction = 8}));
    CHECK(load_settings(utf8(file)) == old);
    CHECK(!save_settings(utf8(folder / "no such folder" / "settings.txt"), old));
}

TEST_CASE("the best score has its own file with the same care") {
    const fs::path folder = make_folder("best-score");
    const fs::path file = folder / "best_score.txt";
    CHECK(load_best_score(utf8(file)) == 0);
    CHECK(save_best_score(utf8(file), 4550));
    CHECK(save_best_score(utf8(file), 5000));
    CHECK(load_best_score(utf8(file)) == 5000);
    CHECK(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 1);
    // A save that fails keeps the old one.
    fs::create_directories(folder / "best_score.txt.new" / "in the way");
    CHECK(!save_best_score(utf8(file), 6000));
    CHECK(load_best_score(utf8(file)) == 5000);
    write(file, "best_score = 7\n" + std::string(std::size_t{1} << 20U, '\n'));
    CHECK(load_best_score(utf8(file)) == 0);
}
