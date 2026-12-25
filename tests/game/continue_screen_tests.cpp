// The screen "Continue?" after a lost fight.
#include "game/game.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "test_game.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::game::FirstScreen;
using insert_beat::test::check_column;
using insert_beat::test::overlap;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;

namespace {

void press(const TestGame& game, std::string_view id) {
    game.click(id);
    REQUIRE(game.update());
}

// Ends each turn until the player has lost.
void lose(const TestGame& game) {
    for (int frame = 0; frame < 6000 && !game.shows("lost"); ++frame) {
        if (!game.focus().empty()) {
            game.click("end-turn");
        }
        REQUIRE(game.update());
    }
    REQUIRE(game.shows("lost"));
}

// The times at which the number on the screen changes, and the numbers.
struct Change {
    double time;
    std::string number;
};
std::vector<Change> watch_numbers(PlayedGame& play, double seconds) {
    std::vector<Change> changes{{.time = play.now(), .number = play.game.text_of("number")}};
    for (const double end = play.now() + seconds; play.now() < end;) {
        play.run_frame();
        const std::string number = play.game.text_of("number");
        if (number != changes.back().number) {
            changes.push_back({.time = play.now(), .number = number});
        }
    }
    return changes;
}

} // namespace

TEST_CASE("a lost fight goes on to Continue?, and each try there is easier and costs the same") {
    const TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.update());
    lose(game);
    CHECK(game.focus() == "go-on");
    CHECK(!game.shows("got-tokens"));
    const rkui_rect go_on = game.box_of("go-on");
    press(game, "go-on");
    CHECK(game.text_of("number") == "9");
    CHECK(game.focus() == "continue");
    CHECK(game.text_of("enemy-start") == "The machine starts with 45 of its 50 health.");
    CHECK(game.text_of("cost") == "It costs 500 points.");
    check_column(game, {"number", "full-health", "enemy-start", "cost"});
    // A second click of a double click does nothing.
    CHECK(!overlap(go_on, game.box_of("continue")));
    CHECK(!overlap(go_on, game.box_of("to-title")));
    // Escape is no choice here.
    CHECK(rkui_back(game.game->ui(), nullptr) == RKUI_OK);
    REQUIRE(game.update());
    const rkui_rect again = game.box_of("continue");
    // Two clicks between two frames are one try.
    game.click("continue");
    press(game, "continue");
    CHECK(game.text_of("enemy-name") == "Claw machine");
    CHECK(game.text_of("enemy-health") == "45 / 45");
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(!overlap(again, game.box_of("end-turn")));
    CHECK(!overlap(again, game.box_of("card-4")));
    lose(game);
    press(game, "go-on");
    CHECK(game.text_of("enemy-start") == "The machine starts with 40 of its 50 health.");
    CHECK(game.problems.empty());
}

TEST_CASE("Back to the title at Continue? ends the game with no score") {
    const TestGame game({.first_screen = FirstScreen::try_again});
    REQUIRE(game.update());
    CHECK(game.text_of("enemy-start") == "The machine starts with 63 of its 70 health.");
    const rkui_rect leave = game.box_of("to-title");
    press(game, "to-title");
    CHECK(game.focus() == "play");
    for (const std::string_view id : {"play", "settings", "quit"}) {
        CHECK(!overlap(leave, game.box_of(id)));
    }
    CHECK(!game.shows("best-score"));
    CHECK(game.saved_best_scores.empty());
}

TEST_CASE("the countdown shows each number for one beat of the music, and then waits at 0") {
    // The device tells the right delay, so the picture has it too.
    PlayedGame play({.first_screen = FirstScreen::try_again});
    const std::vector<Change> changes = watch_numbers(play, 6.0);
    REQUIRE(changes.size() == 10);
    for (int number = 9; number >= 0; --number) {
        const Change& change = changes.at(static_cast<std::size_t>(9 - number));
        CHECK(change.number == std::to_string(number));
        if (number < 9) {
            const double beats = (change.time - play.first_beat()) / PlayedGame::seconds_in_a_beat;
            CHECK(std::abs(beats - (9 - number)) < 0.1);
        }
    }
    CHECK(play.game.shows("no-hurry"));
    play.skip(20.0);
    CHECK(play.game.text_of("number") == "0");
    CHECK(play.game.focus() == "continue");
    play.press_at(play.now(), "continue");
    CHECK(play.game.text_of("enemy-health") == "63 / 63");
    CHECK(play.game.problems.empty());
}

namespace {

void check_countdown_after_a_fight(bool late) {
    PlayedGame play;
    play.skip(1.0);
    while (!play.game.shows("result")) {
        play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
        play.skip(4.0);
    }
    const double beat = play.next_beat();
    // Early and late in a beat. The 9 always shows for about one beat.
    play.press_at(beat + (late ? 0.4 : 0.1), "go-on");
    const std::vector<Change> changes = watch_numbers(play, 6.0);
    REQUIRE(changes.size() == 10);
    CHECK(std::abs(changes[1].time - beat - (late ? 1.0 : 0.5)) < 0.04);
    for (std::size_t change = 2; change < changes.size(); ++change) {
        CHECK(std::abs(changes[change].time - changes[change - 1].time - 0.5) < 0.02);
    }
}

} // namespace

TEST_CASE("the countdown stays on the beat when it starts in the music of the end") {
    check_countdown_after_a_fight(false);
    check_countdown_after_a_fight(true);
}

TEST_CASE("the countdown goes on when a new audio device plays the sound later") {
    PlayedGame play({.first_screen = FirstScreen::try_again});
    play.run_to(play.next_beat() + 1.05);
    const int before = std::stoi(play.game.text_of("number"));
    // The player hears the last beat a second time.
    play.game.game->set_device_delay(0.4F);
    const std::vector<Change> changes = watch_numbers(play, 1.2);
    REQUIRE(changes.size() >= 2);
    CHECK(changes.size() <= 3);
    for (std::size_t change = 1; change < changes.size(); ++change) {
        CHECK(changes[change].number == std::to_string(before - static_cast<int>(change)));
    }
}

TEST_CASE("with no audio device, the countdown has 120 beats in a minute") {
    const TestGame game({.first_screen = FirstScreen::try_again});
    // A quarter of a second in each step. The 9 shows for a whole beat too.
    for (int step = 1; step <= 40; ++step) {
        for (int frame = 0; frame < 15; ++frame) {
            REQUIRE(game.update());
        }
        const int beats = (step - 1) / 2;
        if (step % 2 == 1) {
            CHECK(game.text_of("number") == std::to_string(beats < 9 ? 9 - beats : 0));
            CHECK(game.shows("no-hurry") == (beats >= 9));
        }
    }
}

// More than 3 flashes in a second can hurt people with photosensitive epilepsy.
TEST_CASE("the countdown flashes 2 times in a second, and it is quiet at 0") {
    PlayedGame play({.first_screen = FirstScreen::try_again});
    play.skip(1.0);
    int flashes = 0;
    float last = 0.0F;
    for (int frame = 0; frame < 120; ++frame) {
        play.run_frame();
        const float glow = std::stof(play.game.style_of("glow", "opacity"));
        flashes += glow > last + 0.5F ? 1 : 0;
        last = glow;
    }
    CHECK(flashes == 4);
    play.skip(4.0);
    REQUIRE(play.game.text_of("number") == "0");
    for (int frame = 0; frame < 60; ++frame) {
        play.run_frame();
        CHECK(std::stof(play.game.style_of("glow", "opacity")) == 0.0F);
    }
}
