#include "game/settings.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "test_game.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using insert_beat::game::BeatLevel;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;

// All fights here have seed 7: card-0 is Quick jab with 6 damage, and 9 on the
// beat. The beats have the numbers 0, 1, 2 and so on from the start of the music.

namespace {

// More than the time from a press to its hit.
constexpr double hit_time = 0.5;

// The health of the enemy after the player played card-0 at this time.
std::string health_after_press(PlayedGame& play, double choose, double time) {
    play.press_at(choose, "card-0");
    play.press_at(time, "card-0");
    play.skip(hit_time);
    CHECK(play.game.problems.empty());
    return play.game.text_of("enemy-health");
}

} // namespace

TEST_CASE("a card is on the beat up to 0.1 s before and after the beat that the player hears") {
    for (const double delay : {0.0, 0.2}) {
        for (const double from_beat : {-0.09, 0.09}) {
            PlayedGame play({.output_delay = delay});
            play.skip(0.3);
            CHECK(health_after_press(play, play.beat(1.5), play.beat(3.0) + from_beat) ==
                  "41 / 50");
        }
        for (const double from_beat : {-0.11, 0.11}) {
            PlayedGame play({.output_delay = delay});
            play.skip(0.3);
            CHECK(health_after_press(play, play.beat(1.0), play.beat(3.0) + from_beat) ==
                  "44 / 50");
        }
    }
}

TEST_CASE("with the level wide, a card is on the beat up to 0.16 s before and after it") {
    for (const double from_beat : {-0.17, -0.15, 0.15, 0.17}) {
        PlayedGame play({.settings = {{.beat_level = BeatLevel::wide}}});
        play.skip(0.3);
        const bool on_beat = std::abs(from_beat) < 0.16;
        CHECK(health_after_press(play, play.beat(1.0), play.beat(3.0) + from_beat) ==
              (on_beat ? "41 / 50" : "44 / 50"));
    }
}

TEST_CASE("with the level always, each card gets its bonus, and the fourth is an overdrive") {
    PlayedGame play({.settings = {{.beat_level = BeatLevel::always}}});
    play.skip(3.6);
    for (std::size_t cards = 1; cards <= 3; ++cards) {
        play.play_card("card-0", false);
        CHECK(play.game.text_of("verdict") == "On the beat!");
        CHECK(play.game.count(".lamp.on") == static_cast<int>(cards));
        play.skip(0.7);
        CHECK(play.layers().size() == 1 + cards);
    }
    play.press_at(play.now(), "end-turn");
    play.skip(4.0);
    play.play_card("card-0", false);
    CHECK(play.game.text_of("verdict") == "Overdrive!");
    CHECK(play.game.problems.empty());
}

TEST_CASE("the level always needs no audio device") {
    TestGame game(
        {.seed = 7, .start_with_fight = true, .settings = {{.beat_level = BeatLevel::always}}});
    REQUIRE(game.update());
    game.click("card-0");
    REQUIRE(game.update());
    game.click("card-0");
    REQUIRE(game.update());
    REQUIRE(game.update());
    CHECK(game.text_of("enemy-health") == "41 / 50");
    CHECK(game.count(".lamp.on") == 1);
    CHECK(game.problems.empty());
}

// The first press is on one side of the edge, and the second one on the other.
TEST_CASE("two presses in one frame each have their own time") {
    for (const bool plays_on_beat : {true, false}) {
        PlayedGame play;
        play.skip(1.0);
        const double edge = play.beat(4.0) + (plays_on_beat ? -0.1 : 0.1);
        play.run_to(edge + 0.003);
        play.press_before_now(edge - 0.003, "card-0");
        play.press_before_now(edge + 0.003, "card-0");
        play.skip(hit_time);
        CHECK(play.game.text_of("enemy-health") == (plays_on_beat ? "41 / 50" : "44 / 50"));
    }
}

TEST_CASE("a press in the first bar counts too") {
    PlayedGame play;
    play.run(0.1);
    CHECK(health_after_press(play, play.beat(1.0), play.beat(2.0)) == "41 / 50");
}

namespace {

// The first sample that is not the same in two games.
std::size_t first_difference(const PlayedGame& one, const PlayedGame& other) {
    constexpr float same = 0.003F;
    const std::size_t size = std::min(one.sound().size(), other.sound().size());
    for (std::size_t sample = 0; sample < size; ++sample) {
        if (std::abs(one.sound()[sample] - other.sound()[sample]) > same) {
            return sample / 2;
        }
    }
    return size / 2;
}

// Runs until the element shows, and gives the time. Nothing after a second.
std::optional<double> time_of(PlayedGame& play, std::string_view id) {
    const double end = play.now() + 1.0;
    while (!play.game.shows(id)) {
        if (play.now() > end) {
            return std::nullopt;
        }
        play.run_frame();
    }
    return play.now();
}

// The distance to the nearest line, in seconds.
double from_line(double time, double lines_in_a_beat) {
    const double line = time / PlayedGame::seconds_in_a_beat * lines_in_a_beat;
    return std::abs(line - std::round(line)) * PlayedGame::seconds_in_a_beat / lines_in_a_beat;
}

} // namespace

TEST_CASE("the number and the lost health show when the player hears the hit, on a quarter of a "
          "beat") {
    for (const double delay : {0.0, 0.03, 0.2}) {
        // The same presses, but the second one chooses another card. So the only
        // difference in the sound is the hit.
        PlayedGame play({.output_delay = delay});
        PlayedGame other({.output_delay = delay});
        for (PlayedGame* const game : {&play, &other}) {
            game->skip(0.5);
            game->press_at(game->beat(2.0), "card-0");
            game->press_at(game->beat(3.0) + 0.15, game == &play ? "card-0" : "card-1");
        }
        const double press = play.now();
        CHECK(play.game.text_of("enemy-health") == "50 / 50");
        const std::optional<double> shown = time_of(play, "enemy-hit-0");
        REQUIRE(shown.has_value());
        CHECK(play.game.text_of("enemy-health") == "44 / 50");
        play.run(0.5);
        other.run(play.now() - other.now());

        const double heard = play.heard_time(first_difference(play, other));
        CHECK(*shown >= heard - 0.004);
        CHECK(*shown <= heard + PlayedGame::frame_seconds + 0.004);
        CHECK(from_line(heard - play.first_beat(), 4.0) < 0.004);
        CHECK(heard - press <= 0.125 + delay + (2.0 * PlayedGame::frame_seconds));
    }
}

TEST_CASE("the numbers of two hits on one quarter of a beat do not hide each other") {
    PlayedGame play;
    play.skip(0.5);
    for (const double after_beat : {0.02, 0.04, 0.06, 0.08}) {
        play.press_at(play.beat(3.0) + after_beat, "card-0");
    }
    REQUIRE(time_of(play, "enemy-hit-0").has_value());
    REQUIRE(play.game.shows("enemy-hit-1"));
    CHECK(play.game.text_of("enemy-health") == "32 / 50");
    const rkui_rect first = play.game.box_of("enemy-hit-0");
    const rkui_rect second = play.game.box_of("enemy-hit-1");
    CHECK((second.y >= first.y + first.height || second.x >= first.x + first.width));
}

TEST_CASE("each kind of card has its sound") {
    PlayedGame play;
    play.skip(1.0);
    play.press_at(play.now(), "card-0");
    // Each press clicks at once.
    CHECK(play.game.playing("ui_press") == 1);
    play.skip(0.5);
    CHECK(play.game.playing("ui_press") == 0);
    play.press_at(play.now() + 0.05, "card-0");
    CHECK(play.game.playing("ui_press") == 1);
    CHECK(play.game.playing("hit") == 1);
    CHECK(play.game.playing("block") == 0);
    play.press_at(play.now() + 0.05, "card-1");
    play.press_at(play.now() + 0.05, "card-1");
    CHECK(play.game.playing("block") == 1);
    play.skip(1.0);
    CHECK(play.game.playing("hit") == 0);
    CHECK(play.game.playing("metronome") == 0);
    play.press_at(play.now(), "end-turn");
    play.skip(4.0);
    REQUIRE(play.game.count("#card-2.metronome") == 1);
    play.press_at(play.now(), "card-2");
    play.press_at(play.now() + 0.05, "card-2");
    CHECK(play.game.playing("metronome") == 1);
    CHECK(play.game.problems.empty());
}

namespace {

int number_in(const std::string& text) {
    int number = 0;
    const std::from_chars_result result =
        std::from_chars(text.data(), text.data() + text.size(), number);
    CHECK(result.ec == std::errc{});
    return number;
}

// Watches the numbers over the enemy. The sum of all numbers must be the health
// that the enemy lost.
struct Numbers {
    int sum = 0;
    int last_health = 50;
    std::array<bool, 3> showed{};

    void look(const PlayedGame& play) {
        const int health = number_in(play.game.text_of("enemy-health"));
        CHECK(health <= last_health);
        last_health = health;
        int place = 0;
        for (bool& showed_before : showed) {
            const std::string id = std::format("enemy-hit-{}", place);
            ++place;
            const bool shows = play.game.shows(id);
            if (shows && !showed_before) {
                sum -= number_in(play.game.text_of(id));
            }
            showed_before = shows;
        }
        CHECK(50 - health == sum);
    }

    void run(PlayedGame& play, double seconds) {
        const double end = play.now() + seconds;
        while (play.now() < end) {
            play.run_frame();
            look(play);
        }
    }
};

} // namespace

// Each press comes in the next frame, so more than one hit waits at a time, and
// the turn ends before the player hears them.
TEST_CASE("very fast presses and End turn lose no hit and double none") {
    PlayedGame play;
    Numbers numbers;
    numbers.run(play, 1.0);
    for (int turns = 0; turns < 12 && !play.game.shows("won"); ++turns) {
        for (std::string card = play.game.first(".quick_jab:not(:disabled)"); !card.empty();
             card = play.game.first(".quick_jab:not(:disabled)")) {
            for (int presses = 0; presses < 2; ++presses) {
                play.press_at(play.now() + PlayedGame::frame_seconds, card);
                numbers.look(play);
            }
        }
        play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
        numbers.look(play);
        numbers.run(play, 0.6);
        for (int parts = 0; parts < 12; ++parts) {
            play.skip(0.3);
            numbers.look(play);
        }
    }
    CHECK(play.game.shows("won"));
    CHECK(numbers.sum == 50);
    CHECK(play.game.problems.empty());
}

TEST_CASE("a hit also shows when the audio device takes no sound any more") {
    PlayedGame play;
    play.skip(1.0);
    play.press_at(play.now(), "card-0");
    play.press_at(play.now() + 0.1, "card-0");
    for (int frame = 0; frame < 75; ++frame) {
        play.run_silent_frame();
    }
    CHECK(play.game.text_of("enemy-health") != "50 / 50");
    CHECK(play.game.problems.empty());
}

TEST_CASE("the hit of the enemy lands on a beat, with its sound") {
    for (const double delay : {0.0, 0.2}) {
        PlayedGame play({.output_delay = delay});
        play.run(1.3);
        play.press_at(play.now(), "end-turn");
        const double press = play.now();
        play.run(0.4);
        CHECK(play.game.text_of("player-health") == "50 / 50");
        const std::optional<double> shown = time_of(play, "player-hit");
        REQUIRE(shown.has_value());
        CHECK(play.game.playing("enemy_hit") == 1);
        CHECK(play.game.text_of("player-health") == "43 / 50");
        CHECK(play.game.count(".machine.hits") == 1);
        const double beats = (*shown - play.first_beat()) / PlayedGame::seconds_in_a_beat;
        CHECK((beats - std::floor(beats + 0.01)) * PlayedGame::seconds_in_a_beat <=
              PlayedGame::frame_seconds + 0.004);
        CHECK(*shown - press < 1.1 + delay);
        play.skip(2.0);
        CHECK(play.game.count(".card") == 5);
        CHECK(play.game.problems.empty());
    }
}

TEST_CASE("the music starts with the fill and goes on in all turns, also after its last bar") {
    PlayedGame play;
    play.run(0.5);
    CHECK(play.section() == "fill");
    play.run_to(play.beat(4.0) - 0.05);
    CHECK(play.section() == "fill");
    play.run_to(play.beat(4.0) + 0.05);
    // The battle has 64 beats.
    const double end = play.beat(4.0 + 64.0 + 2.0);
    double next_turn = play.now();
    while (play.now() < end) {
        if (play.now() >= next_turn && !play.game.shows("lost")) {
            play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
            next_turn = play.now() + 7.0;
        }
        play.skip(0.1);
        CHECK(play.section() == "battle");
    }
    CHECK(play.game.problems.empty());
}

namespace {

// The echo of the fill is over then.
constexpr double after_the_fill = 3.6;

} // namespace

TEST_CASE("each lamp turns a layer of the music on, and a miss turns them off") {
    PlayedGame play;
    play.skip(after_the_fill);
    CHECK(play.layers().size() == 1);
    for (std::size_t cards = 1; cards <= 3; ++cards) {
        play.play_card("card-0", true);
        play.run(0.6);
        CHECK(play.layers().size() == 1 + cards);
    }
    // The lamps and the layers stay on in the next turn.
    play.press_at(play.now(), "end-turn");
    play.skip(4.0);
    CHECK(play.layers().size() == 4);
    play.play_card("card-0", false);
    play.skip(1.2);
    CHECK(play.layers().size() == 1);
    CHECK(play.section() == "battle");
}

namespace {

// Three cards on the beat, and End turn. The next card on the beat is the
// overdrive.
void go_to_the_overdrive(PlayedGame& play) {
    play.skip(after_the_fill);
    for (int cards = 0; cards < 3; ++cards) {
        play.play_card("card-0", true);
        play.run(0.1);
    }
    play.press_at(play.now(), "end-turn");
    play.skip(4.0);
    CHECK(play.layers().size() == 4);
}

} // namespace

TEST_CASE("an overdrive has its own sound, and the music gets quieter for it") {
    PlayedGame play;
    go_to_the_overdrive(play);
    const float before = std::ranges::max(play.layers());
    play.play_card("card-0", true);
    CHECK(play.game.playing("overdrive") == 1);
    float quietest = before;
    for (int frame = 0; frame < 60; ++frame) {
        play.run_frame();
        quietest = std::min(quietest, std::ranges::max(play.layers()));
    }
    CHECK(quietest < before - 6.0F);
    play.skip(1.5);
    CHECK(std::ranges::max(play.layers()) > before - 0.5F);
}

TEST_CASE("after an overdrive all layers play for two bars, and then they follow the lamps") {
    PlayedGame play;
    go_to_the_overdrive(play);
    play.play_card("card-0", true);
    play.skip(3.8);
    CHECK(play.layers().size() == 4);
    play.skip(1.4);
    CHECK(play.layers().size() == 1);
}

TEST_CASE("a card on the beat keeps the layers of an overdrive, and a miss ends them") {
    PlayedGame play;
    go_to_the_overdrive(play);
    play.play_card("card-0", true);
    play.play_card("card-0", true);
    play.skip(1.0);
    CHECK(play.layers().size() == 4);
    play.play_card("card-0", false);
    play.skip(1.1);
    CHECK(play.layers().size() == 1);
}

namespace {

// Plays all attacks of each turn until the fight is over.
void play_to_the_end(PlayedGame& play) {
    for (int turns = 0; turns < 12; ++turns) {
        for (std::string card = play.game.first(".quick_jab:not(:disabled)"); !card.empty();
             card = play.game.first(".quick_jab:not(:disabled)")) {
            play.press_at(play.now() + PlayedGame::frame_seconds, card);
            play.press_at(play.now() + PlayedGame::frame_seconds, card);
        }
        if (play.game.text_of("enemy-health") == "0 / 50" || play.game.count(".card") == 0) {
            return;
        }
        play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
        play.skip(4.0);
    }
}

} // namespace

TEST_CASE("the end of the fight has its music, and Play again starts with the fill") {
    PlayedGame play;
    play.skip(1.0);
    play_to_the_end(play);
    // At most one bar later.
    play.skip(2.2);
    CHECK(play.section() == "end");
    REQUIRE(play.game.shows("won"));
    play.press_at(play.now(), "play-again");
    play.run(0.5);
    CHECK(play.section() == "fill");
    CHECK(play.game.problems.empty());
}

namespace {

// The number after `function` in the transform of the element, for example 24
// for "translate(24px, 0px)".
double transform_of(const PlayedGame& play, std::string_view id, std::string_view function) {
    const std::string transform = play.game.style_of(id, "transform");
    CHECK(transform.starts_with(function));
    return std::strtod(transform.c_str() + function.size(), nullptr);
}

} // namespace

TEST_CASE("the marks are ahead by the time that the picture needs to the player") {
    constexpr double picture_delay = 0.05;
    PlayedGame play;
    play.game.game->set_picture_delay(static_cast<float>(picture_delay));
    play.skip(1.0);
    play.run_to(play.beat(5.0) - picture_delay - (1.5 * PlayedGame::frame_seconds));
    const double edge = static_cast<double>(play.game.box_of("ring").width) / 2.0;
    CHECK(std::abs(transform_of(play, "mark-0", "translate(") - edge) < 5.0);
    // It is only for the eye. The press still counts for the ear.
    play.play_card("card-0", true);
    CHECK(play.game.text_of("verdict") == "On the beat!");
    play.press_at(play.now(), "card-0");
    play.press_at(play.next_beat() - 0.11, "card-0");
    CHECK(play.game.text_of("verdict") == "Missed");
}

TEST_CASE("the light of the ring never comes more than 2 times in a second, also after Play "
          "again") {
    PlayedGame play;
    play.skip(1.0);
    play_to_the_end(play);
    play.skip(2.2);
    REQUIRE(play.game.shows("won"));
    const auto glow = [&] {
        return std::strtod(play.game.style_of("glow", "opacity").c_str(), nullptr);
    };
    std::vector<double> flashes;
    double last_glow = 1.0;
    const auto look_until = [&](double time) {
        while (play.now() < time) {
            play.run_frame();
            if (glow() > last_glow + 0.1) {
                flashes.push_back(play.now());
            }
            last_glow = glow();
        }
    };
    // Between two beats.
    look_until(play.next_beat() + 0.7);
    play.press_before_now(play.now(), "play-again");
    look_until(play.now() + 2.0);
    CHECK(play.section() == "fill");
    REQUIRE(flashes.size() >= 4);
    for (std::size_t flash = 1; flash < flashes.size(); ++flash) {
        CHECK(flashes.at(flash) - flashes.at(flash - 1) > 0.45);
    }
}

TEST_CASE("the music of the end plays once") {
    PlayedGame play;
    play.skip(1.0);
    play_to_the_end(play);
    play.skip(12.0);
    CHECK(play.section().empty());
    CHECK(play.game.shows("won"));
}

TEST_CASE("a lost fight has the music of the end too, and the title screen has no music") {
    PlayedGame play;
    play.skip(1.0);
    for (int turns = 0; turns < 8; ++turns) {
        play.press_at(play.now(), "end-turn");
        play.skip(3.5);
    }
    REQUIRE(play.game.shows("lost"));
    CHECK(play.section() == "end");
    play.press_at(play.now(), "to-title");
    play.run(0.1);
    CHECK(play.game.shows("play"));
    CHECK(play.section().empty());
    // It fades, and does not stop at once.
    CHECK(!play.layers().empty());
    play.skip(1.0);
    CHECK(play.layers().empty());
    play.press_at(play.now(), "play");
    play.run(0.5);
    CHECK(play.section() == "fill");
    CHECK(play.game.problems.empty());
}

// The game stands still while its window is hidden, but the device goes on.
TEST_CASE("the music goes on when the game runs no frame for a long time") {
    PlayedGame play;
    play.run_to(play.beat(6.0));
    for (int blocks = 0; blocks < 35 * 60; ++blocks) {
        play.take_sound();
    }
    CHECK(play.section() == "battle");
    play.run(0.1);
    CHECK(play.section() == "battle");
    play.play_card("card-0", true);
    play.run(0.5);
    CHECK(play.game.text_of("enemy-health") == "41 / 50");
}

TEST_CASE("the marks reach the ring exactly on the beat that the player hears") {
    for (const double delay : {0.0, 0.2}) {
        PlayedGame play({.output_delay = delay});
        play.skip(1.0);
        play.run_to(play.beat(5.0) - (1.5 * PlayedGame::frame_seconds));
        CHECK(play.game.count(".beat.rests") == 0);
        CHECK(play.game.count(".mark") == 8);
        const double edge = static_cast<double>(play.game.box_of("ring").width) / 2.0;
        // A mark runs 80 pixels in one beat, so less than 3 in one frame.
        CHECK(std::abs(transform_of(play, "mark-0", "translate(") - edge) < 5.0);
        CHECK(std::abs(transform_of(play, "mark-1", "translate(") + edge) < 5.0);
        // The ring is the largest on the beat.
        CHECK(transform_of(play, "ring", "scale(") < 1.01);
        play.run_to(play.beat(5.0) + 0.001);
        CHECK(transform_of(play, "ring", "scale(") > 1.1);
        play.run_to(play.beat(5.5));
        CHECK(std::abs(transform_of(play, "mark-0", "translate(") - edge - 40.0) < 3.0);
        CHECK(play.game.problems.empty());
    }
}

TEST_CASE("the player sees at once if the card was on the beat") {
    PlayedGame play;
    play.skip(after_the_fill);
    CHECK(!play.game.shows("verdict"));
    play.play_card("card-0", true);
    CHECK(play.game.text_of("verdict") == "On the beat!");
    CHECK(play.game.count(".lamp.on") == 1);
    play.skip(1.0);
    CHECK(!play.game.shows("verdict"));
    CHECK(play.game.count(".lamp.on") == 1);
    play.play_card("card-0", false);
    CHECK(play.game.text_of("verdict") == "Missed");
    CHECK(play.game.count(".lamp.on") == 0);
}

TEST_CASE("an overdrive lights all four lamps for a moment, and then they start again") {
    PlayedGame play;
    go_to_the_overdrive(play);
    CHECK(play.game.count(".lamp.on") == 3);
    play.play_card("card-0", true);
    CHECK(play.game.text_of("verdict") == "Overdrive!");
    CHECK(play.game.count(".lamp.on") == 4);
    play.skip(1.0);
    CHECK(play.game.count(".lamp.on") == 0);
    play.play_card("card-0", true);
    CHECK(play.game.count(".lamp.on") == 1);
}

namespace {

// All texts of each card are in the card, one below the other, and no card is
// over another one.
void check_texts_of_hand(const TestGame& game, int count) {
    REQUIRE(game.count(".card") == count);
    const rkui_rect block = game.box_of("block");
    float left = block.x + block.width;
    for (int place = 0; place < count; ++place) {
        const rkui_rect card = game.box_of(std::format("card-{}", place));
        CHECK(card.x >= left);
        left = card.x + card.width;
        float top = card.y;
        for (const std::string_view part : {"name", "effect", "bonus"}) {
            const auto text = game.layout_of(std::format("{}-{}", part, place));
            CHECK(text.scroll_width <= text.border_box.width + 0.5F);
            CHECK(text.border_box.y >= top);
            top = text.border_box.y + text.border_box.height;
        }
        CHECK(top <= card.y + card.height);
    }
    CHECK(left <= game.box_of("end-turn").x);
}

} // namespace

// The most cards that a hand can have here: 5, the one that the claw gave back,
// and 2 from an overdrive with Metronome.
TEST_CASE("a hand with 5, 6 or 7 cards shows all texts of each card") {
    PlayedGame play;
    play.skip(after_the_fill);
    for (int cards = 0; cards < 3; ++cards) {
        play.play_card("card-0", true);
    }
    const auto end_turn = [&] {
        play.press_at(play.now(), "end-turn");
        play.skip(4.0);
    };
    end_turn();
    REQUIRE(play.game.count(".metronome") == 1);
    check_texts_of_hand(play.game, 5);
    end_turn();
    end_turn();
    REQUIRE(play.game.count("#card-4.metronome") == 1);
    check_texts_of_hand(play.game, 6);
    play.play_card("card-4", true);
    CHECK(play.game.text_of("verdict") == "Overdrive!");
    check_texts_of_hand(play.game, 7);
}

TEST_CASE("with a clock but no audio device there is no beat, and the fight goes on") {
    PlayedGame play;
    const auto wait = [&](double seconds) {
        const double end = play.now() + seconds;
        while (play.now() < end) {
            play.run_silent_frame();
        }
    };
    const auto press = [&](std::string_view id) {
        play.press_before_now(play.now(), id);
        play.run_silent_frame();
    };
    wait(1.0);
    CHECK(play.game.count(".beat.rests") == 1);
    CHECK(play.game.count(".mark") == 0);
    press("card-0");
    press("card-0");
    CHECK(play.game.text_of("verdict") == "Missed");
    wait(0.1);
    CHECK(play.game.text_of("enemy-health") == "44 / 50");
    CHECK(play.game.shows("enemy-hit-0"));
    press("end-turn");
    wait(4.0);
    CHECK(play.game.text_of("player-health") == "43 / 50");
    CHECK(play.game.count(".card") == 5);
    CHECK(play.game.problems.empty());
}
