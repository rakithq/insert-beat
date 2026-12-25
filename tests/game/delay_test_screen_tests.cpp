#include "game/settings.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <array>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>

using insert_beat::game::BeatLevel;
using insert_beat::game::Settings;
using insert_beat::test::PlayedGame;
using insert_beat::test::PlayedGameOptions;
using insert_beat::test::TestGame;

namespace {

constexpr double seconds_in_a_click = 0.8;
// More than the time in which the buttons after the test do nothing.
constexpr double locked_time = 1.7;

// Headphones that need 0.25 s, on a computer that knows only 0.03 s of it.
constexpr double heard_delay = 0.25;
constexpr double reported_delay = 0.03;
constexpr int right_correction = 220;

PlayedGameOptions first_start(double output_delay = heard_delay, double reported = reported_delay) {
    return {
        .output_delay = output_delay,
        .reported_delay = reported,
        .settings = std::nullopt,
        .start_with_fight = false,
    };
}

// Presses the button on the next 16 clicks that the player hears. No player is
// perfect, and the player can also be `late` each time.
void press_on_clicks(PlayedGame& play, double late = 0.0) {
    constexpr std::array errors{
        0.012, -0.03, 0.001,  -0.001, 0.02,  -0.008, 0.04,  -0.015,
        0.005, 0.03,  -0.004, -0.022, 0.009, -0.05,  0.016, -0.011,
    };
    double click = play.first_beat() + seconds_in_a_click;
    for (const double error : errors) {
        while (click + error + late < play.now() + 0.05) {
            click += seconds_in_a_click;
        }
        play.press_at(click + error + late, "press");
        click += seconds_in_a_click;
    }
}

bool is_near(int value, int expected) {
    // The beat of the library is up to 3 ms wrong.
    return std::abs(value - expected) <= 4;
}

// Opens the test from the title screen.
void open_test_again(PlayedGame& play) {
    play.press_at(play.now(), "settings");
    play.press_at(play.now(), "start-test");
    REQUIRE(play.game.shows("press"));
    // After the sound of the button.
    play.skip(0.5);
    play.listen_from_now();
    play.skip(0.9);
}

// Plays Quick jab for the player who hears the sound late, and tells if it got
// its bonus. `late` is the habit of the player.
bool hits_the_beat(const Settings& settings, double output_delay, double reported,
                   double late = 0.0) {
    PlayedGame play(
        {.output_delay = output_delay, .reported_delay = reported, .settings = settings});
    play.skip(0.6);
    play.press_at(play.beat(2.0), "card-0");
    play.press_at(play.beat(4.0) + late, "card-0");
    return play.game.text_of("verdict") == "On the beat!";
}

} // namespace

TEST_CASE("the first start asks for the test, and after it the beat is the one of the headphones") {
    PlayedGame play(first_start());
    REQUIRE(play.game.shows("press"));
    CHECK(play.game.focus() == "press");
    CHECK(play.game.text_of("count") == "0 of 16");
    play.skip(0.9);
    press_on_clicks(play);
    REQUIRE(play.game.shows("correction"));
    REQUIRE(play.game.saved.size() == 1);
    const Settings found = play.game.saved.front();
    CHECK(is_near(found.delay_correction, right_correction));
    CHECK(play.game.text_of("correction") ==
          std::format("The sound delay is {} milliseconds.", found.delay_correction));

    CHECK(!hits_the_beat({}, heard_delay, reported_delay));
    CHECK(hits_the_beat(found, heard_delay, reported_delay));

    // The same game uses it at once.
    play.skip(locked_time);
    CHECK(play.game.focus() == "done");
    const rkui_rect done = play.game.box_of("done");
    play.press_at(play.now(), "done");
    REQUIRE(play.game.shows("play"));
    // A double click must not start a fight or end the game.
    CHECK(done.x > play.game.box_of("play").x + play.game.box_of("play").width);
    play.skip(0.5);
    play.listen_from_now();
    play.press_at(play.now(), "play");
    play.skip(0.6);
    play.press_at(play.now(), "go-on");
    play.skip(1.2);
    CHECK(play.section() == "fill");
    play.press_at(play.next_beat() + 1.0, "card-0");
    play.press_at(play.next_beat() + 0.5, "card-0");
    CHECK(play.game.text_of("verdict") == "On the beat!");
    CHECK(play.game.problems.empty());
}

TEST_CASE("the test also helps a player who always presses early") {
    constexpr double delay = 0.15;
    constexpr double early = -0.12;
    PlayedGame play(first_start(delay, delay));
    play.skip(0.9);
    press_on_clicks(play, early);
    REQUIRE(play.game.saved.size() == 1);
    CHECK(is_near(play.game.saved.front().delay_correction, -120));
    CHECK(!hits_the_beat({}, delay, delay, early));
    CHECK(hits_the_beat(play.game.saved.front(), delay, delay, early));
}

TEST_CASE("a second test makes the first one better") {
    PlayedGame play(first_start());
    play.skip(0.9);
    press_on_clicks(play, 0.05);
    REQUIRE(play.game.saved.size() == 1);
    CHECK(is_near(play.game.saved.back().delay_correction, right_correction + 50));
    // The silence before the new clicks is no problem of the audio device.
    play.skip(5.0);
    play.press_at(play.now(), "again");
    CHECK(!play.game.shows("silent"));
    CHECK(play.game.focus() == "press");
    CHECK(play.game.text_of("count") == "0 of 16");
    CHECK(play.game.count(".lamp.on") == 0);
    play.skip(0.5);
    play.listen_from_now();
    play.skip(0.9);
    press_on_clicks(play);
    REQUIRE(play.game.saved.size() == 2);
    CHECK(is_near(play.game.saved.back().delay_correction, right_correction));
}

TEST_CASE("a test that starts from a wrong correction finds the right one") {
    for (const int wrong : {500, -900, 900}) {
        PlayedGame play({
            .output_delay = heard_delay,
            .reported_delay = reported_delay,
            .settings = {{.delay_correction = wrong, .beat_level = BeatLevel::wide}},
            .start_with_fight = false,
        });
        open_test_again(play);
        press_on_clicks(play);
        REQUIRE(play.game.saved.size() == 1);
        CHECK(is_near(play.game.saved.front().delay_correction, right_correction));
        CHECK(play.game.saved.front().beat_level == BeatLevel::wide);
        play.skip(locked_time);
        play.press_at(play.now(), "done");
        CHECK(play.game.shows("start-test"));
    }
}

TEST_CASE("presses that are too different keep the old correction") {
    PlayedGame play({
        .output_delay = heard_delay,
        .settings = {{.delay_correction = 30}},
        .start_with_fight = false,
    });
    open_test_again(play);
    for (int press = 0; press < 16; ++press) {
        // 0.8 and 1.1 seconds do not fit together, so each press is at another
        // place between two clicks.
        play.press_at(play.now() + 1.1, "press");
    }
    REQUIRE(play.game.shows("too-different"));
    CHECK(!play.game.shows("found"));
    CHECK(play.game.saved.empty());
    CHECK(play.game.focus().empty());
    play.skip(locked_time);
    CHECK(play.game.focus() == "again");
    CHECK(play.game.text_of("again") == "Try again");
    CHECK(play.game.text_of("skip") == "Back");
    play.press_at(play.now(), "skip");
    CHECK(play.game.text_of("correction") == "30 ms");
    CHECK(play.game.problems.empty());
}

TEST_CASE("only presses while the player hears the clicks count, and each has its own time") {
    PlayedGame play(first_start());
    play.press_before_now(play.now(), "press");
    play.run_frame();
    CHECK(play.game.text_of("count") == "0 of 16");
    play.skip(1.0);
    // Two presses in one frame.
    play.press_before_now(play.now() - 0.01, "press");
    play.press_before_now(play.now(), "press");
    play.run_frame();
    CHECK(play.game.text_of("count") == "2 of 16");
    CHECK(play.game.count(".lamp.on") == 2);
}

TEST_CASE("a press counts when the button goes down") {
    PlayedGame play(first_start());
    play.skip(1.0);
    play.game.game->set_press_time(PlayedGame::clock_time(play.now()));
    play.game.point_at("press");
    play.game.button(true);
    play.run_frame();
    CHECK(play.game.text_of("count") == "1 of 16");
    play.game.button(false);
    play.run_frame();
    CHECK(play.game.text_of("count") == "1 of 16");
}

TEST_CASE("the button of the test makes no sound") {
    PlayedGame play(first_start());
    play.skip(1.0);
    play.press_at(play.now(), "press");
    CHECK(play.game.text_of("count") == "1 of 16");
    CHECK(play.game.playing("ui_press") == 0);
    play.game.point_at("skip");
    play.game.button(true);
    CHECK(play.game.playing("ui_press") == 1);
}

namespace {

void accept(const TestGame& game) {
    CHECK(rkui_accept(game.game->ui(), 1, nullptr) == RKUI_OK);
    CHECK(rkui_accept(game.game->ui(), 0, nullptr) == RKUI_OK);
}

} // namespace

TEST_CASE("a player who goes on with the presses chooses nothing after the test") {
    PlayedGame play(first_start());
    play.skip(0.9);
    press_on_clicks(play);
    REQUIRE(play.game.shows("found"));
    CHECK(play.game.focus().empty());
    // The mouse still is where the test had its button.
    CHECK(play.game.count("#done:hover, #again:hover") == 0);
    const TestGame::Point done = play.game.middle_of("done");
    // The next click would be 0.8 s later, and a slow player presses once more.
    for (int press = 0; press < 3; ++press) {
        accept(play.game);
        play.game.click_at(done);
        play.game.click("again");
        play.skip(0.4);
        CHECK(play.game.shows("found"));
    }
    CHECK(play.layers("delay_test").empty());
    play.skip(0.5);
    CHECK(play.game.focus() == "done");
    accept(play.game);
    play.run_frame();
    CHECK(play.game.shows("play"));
}

TEST_CASE("two presses in the frame of the last press are safe") {
    PlayedGame play(first_start());
    play.skip(0.9);
    for (int press = 0; press < 15; ++press) {
        play.press_at(play.now() + 0.05, "press");
    }
    for (int press = 0; press < 3; ++press) {
        play.press_before_now(play.now(), "press");
    }
    play.run_frame();
    CHECK(!play.game.shows("press"));
    CHECK(play.game.problems.empty());
}

namespace {

// Goes down from the button of the test to Skip.
void skip_with_keys(const TestGame& game) {
    CHECK(rkui_navigate(game.game->ui(), RKUI_NAV_DOWN, nullptr) == RKUI_OK);
    CHECK(game.focus() == "skip");
    accept(game);
}

} // namespace

TEST_CASE("Skip keeps the settings, and the game does not ask again") {
    for (const bool with_escape : {false, true}) {
        PlayedGame play(first_start());
        play.skip(1.0);
        play.press_at(play.now(), "press");
        CHECK(play.game.text_of("skip") == "Skip");
        if (with_escape) {
            CHECK(rkui_back(play.game.game->ui(), nullptr) == RKUI_OK);
        } else {
            skip_with_keys(play.game);
        }
        play.run_frame();
        CHECK(play.game.shows("play"));
        REQUIRE(play.game.saved.size() == 1);
        CHECK(play.game.saved.front() == Settings{});
        play.skip(1.0);
        CHECK(play.layers("delay_test").empty());
    }
}

TEST_CASE("leaving the test in the middle changes nothing") {
    const Settings old{.delay_correction = 77, .beat_level = BeatLevel::wide};
    PlayedGame play({.output_delay = heard_delay, .settings = old, .start_with_fight = false});
    open_test_again(play);
    for (int press = 0; press < 15; ++press) {
        play.press_at(play.now() + 0.05, "press");
    }
    play.press_at(play.now(), "skip");
    REQUIRE(play.game.shows("start-test"));
    CHECK(play.game.text_of("correction") == "77 ms");
    CHECK(play.game.saved.empty());
    play.skip(1.0);
    CHECK(play.layers("delay_test").empty());
}

TEST_CASE("a start with a fight does not ask for the test") {
    PlayedGame play({.settings = std::nullopt});
    CHECK(play.game.shows("end-turn"));
    CHECK(play.game.saved.empty());
}

TEST_CASE("with no audio device the first start shows the title and asks again next time") {
    TestGame game({.settings = std::nullopt});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.shows("play"));
    CHECK(game.saved.empty());
}

namespace {

// Goes on for a time in which the player presses in each frame.
void press_in_each_frame(const TestGame& game, int frames) {
    for (int frame = 0; frame < frames; ++frame) {
        accept(game);
        REQUIRE(game.update());
    }
}

} // namespace

TEST_CASE("with no sound the test counts nothing, says so, and the player can leave it") {
    TestGame game;
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("settings");
    REQUIRE(game.update());
    game.click("start-test");
    REQUIRE(game.update());
    CHECK(!game.shows("silent"));
    press_in_each_frame(game, 150);
    CHECK(game.text_of("count") == "0 of 16");
    CHECK(game.shows("silent"));
    CHECK(!game.shows("help"));
    game.click("skip");
    REQUIRE(game.update());
    CHECK(game.shows("start-test"));
    // With no file, the next start with an audio device asks for the test.
    CHECK(game.saved.empty());
    CHECK(game.problems.empty());
}

TEST_CASE("the music changes from a fight to the test and to a fight again") {
    PlayedGame play({.output_delay = 0.03, .enemy = &insert_beat::rules::enemies::claw_machine});
    play.skip(1.0);
    for (int turns = 0; turns < 8 && !play.game.shows("lost"); ++turns) {
        play.press_at(play.now(), "end-turn");
        play.skip(3.5);
    }
    REQUIRE(play.game.shows("lost"));
    // Each press comes in the next frame, so the old music still fades.
    play.press_at(play.now(), "to-title");
    play.press_at(play.now(), "settings");
    play.press_at(play.now(), "start-test");
    play.skip(0.7);
    CHECK(play.layers("fight").empty());
    CHECK(play.layers("delay_test").size() == 1);
    play.press_at(play.now(), "press");
    CHECK(play.game.text_of("count") == "1 of 16");
    play.press_at(play.now(), "skip");
    play.press_at(play.now(), "back");
    play.press_at(play.now(), "play");
    play.skip(0.7);
    CHECK(play.layers("delay_test").empty());
    CHECK(play.section() == "fill");
    CHECK(play.game.problems.empty());
}

TEST_CASE("another audio device starts the presses again") {
    PlayedGame play(first_start());
    play.skip(1.0);
    play.press_at(play.now(), "press");
    play.press_at(play.now(), "press");
    // The same device tells its delay again.
    play.game.game->set_device_delay(static_cast<float>(reported_delay));
    play.press_at(play.now(), "press");
    CHECK(play.game.text_of("count") == "3 of 16");
    play.game.game->set_device_delay(0.1F);
    play.press_at(play.now(), "press");
    CHECK(play.game.text_of("count") == "1 of 16");
}

TEST_CASE("the correction stays when the delay of the device changes") {
    PlayedGame play({
        .output_delay = heard_delay,
        .reported_delay = reported_delay,
        .settings = {{.delay_correction = right_correction}},
    });
    play.skip(0.6);
    // The same change for the ear of the player.
    constexpr double more = 0.2;
    play.game.game->set_device_delay(static_cast<float>(reported_delay + more));
    play.press_at(play.beat(3.0), "card-0");
    play.press_at(play.beat(5.0) + more, "card-0");
    CHECK(play.game.text_of("verdict") == "On the beat!");
}
