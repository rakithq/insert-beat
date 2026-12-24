#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "test_game.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

using insert_beat::test::TestGame;

TEST_CASE("the title screen loads with no warning about its assets") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    CHECK(title.update());
    CHECK(title.problems.empty());
}

TEST_CASE("a game with no assets does not start and tells the cause") {
    const TestGame title({.assets_folder = INSERT_BEAT_ASSETS "no-such-folder/"});
    CHECK(title.game == nullptr);
    CHECK(!title.problems.empty());
}

TEST_CASE("only Quit ends the game") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    title.click("settings");
    CHECK(!title.game->wants_quit());
    title.click("quit");
    CHECK(title.game->wants_quit());
    CHECK(title.update());
    CHECK(title.problems.empty());
}

TEST_CASE("Settings tells that it is not ready yet") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    CHECK(!title.shows("notice"));
    title.click("settings");
    REQUIRE(title.update());
    CHECK(title.shows("notice"));
    CHECK(title.problems.empty());
}

TEST_CASE("each button plays its sound when it goes down") {
    for (const std::string_view id : {"play", "settings", "quit"}) {
        TestGame title;
        REQUIRE(title.game != nullptr);
        REQUIRE(title.update());
        title.point_at(id);
        CHECK(title.playing("ui_press") == 0);
        title.button(true);
        CHECK(title.playing("ui_press") == 1);
        title.button(false);
        CHECK(title.playing("ui_press") == 1);
        CHECK(title.problems.empty());
    }
}

TEST_CASE("a player with no mouse starts at Play and can go down to Quit") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    CHECK(title.focus() == "play");
    CHECK(rkui_navigate(title.game->ui(), RKUI_NAV_DOWN, nullptr) == RKUI_OK);
    CHECK(title.focus() == "settings");
    CHECK(rkui_navigate(title.game->ui(), RKUI_NAV_DOWN, nullptr) == RKUI_OK);
    CHECK(title.focus() == "quit");
    CHECK(rkui_accept(title.game->ui(), 1, nullptr) == RKUI_OK);
    CHECK(title.playing("ui_press") == 1);
    CHECK(rkui_accept(title.game->ui(), 0, nullptr) == RKUI_OK);
    CHECK(title.game->wants_quit());
}

// With no audio device nothing takes the sounds, so no sound ends.
TEST_CASE("many presses give no problem on a computer with no audio device") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    title.point_at("settings");
    for (int presses = 0; presses < 300; ++presses) {
        title.button(true);
        title.button(false);
        REQUIRE(title.update());
    }
    CHECK(title.problems.empty());
}

TEST_CASE("the screen grows with the height of the window and stays in its middle") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update(1280.0F, 720.0F));
    const TestGame::Point small = title.middle_of("quit");
    CHECK(std::abs(small.x - 640.0F) < 1.0F);
    REQUIRE(title.update(3440.0F, 1440.0F));
    const TestGame::Point large = title.middle_of("quit");
    CHECK(std::abs(large.x - 1720.0F) < 1.0F);
    CHECK(std::abs(large.y - (2.0F * small.y)) < 2.0F);
}

// Half of a screen, and a screen that stands on its side.
TEST_CASE("the notice does not cover the buttons in a narrow window") {
    for (const float height : {1080.0F, 1920.0F}) {
        TestGame title;
        REQUIRE(title.game != nullptr);
        REQUIRE(title.update(960.0F, height));
        title.click("settings");
        REQUIRE(title.update(960.0F, height));
        const rkui_rect quit = title.box_of("quit");
        CHECK(quit.y + quit.height <= title.box_of("notice").y);
        title.click("quit");
        CHECK(title.game->wants_quit());
    }
}

namespace {

// A copy of the assets with another language file. Each test needs its own
// folder, because the tests can run at the same time. The folder is in the build
// directory, so another build does not use it too.
std::string assets_with_texts(std::string_view name, std::string_view texts) {
    namespace fs = std::filesystem;
    const fs::path folder = fs::path(INSERT_BEAT_TEST_FILES) / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    fs::copy(INSERT_BEAT_ASSETS, folder, fs::copy_options::recursive);
    std::ofstream(folder / "text" / "en.txt") << texts;
    return folder.generic_string() + "/";
}

} // namespace

TEST_CASE("the texts come from the language file, and a missing key shows itself and is reported") {
    TestGame title({
        .assets_folder = assets_with_texts("missing-key",
                                           "title.name = X\ntitle.play = Go\ntitle.settings = Y\n"),
    });
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    CHECK(title.text_of("play") == "Go");
    CHECK(title.text_of("quit") == "title.quit");
    REQUIRE(title.problems.size() == 1);
    CHECK(title.problems.front().contains("title.quit"));
}

TEST_CASE("a missing text with numbers shows its key and is reported one time") {
    const TestGame test({
        .assets_folder = assets_with_texts("missing-numbers", "fight.hit = {}\n"),
        .start_with_fight = true,
    });
    REQUIRE(test.game != nullptr);
    REQUIRE(test.update());
    REQUIRE(test.update());
    CHECK(test.text_of("next") == "fight.next_damage");
    CHECK(std::ranges::count_if(test.problems, [](const std::string& problem) {
              return problem.contains("fight.next_damage");
          }) == 1);
}

TEST_CASE("a game with no language file does not start and tells the cause") {
    const std::string folder = assets_with_texts("no-language-file", "");
    std::filesystem::remove(folder + "text/en.txt");
    const TestGame title({.assets_folder = folder});
    CHECK(title.game == nullptr);
    CHECK(!title.problems.empty());
}
