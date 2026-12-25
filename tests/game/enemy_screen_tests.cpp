// The dance machine and the oldest machine on the screen.
#include "game/settings.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::game::BeatLevel;
using insert_beat::rules::Enemy;
using insert_beat::rules::EnemyAction;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;
namespace enemies = insert_beat::rules::enemies;

namespace {

constexpr std::array<std::string_view, 4> arrows{"left", "down", "up", "right"};

// The arrow lights of this turn.
std::array<bool, 4> lit_arrows(const TestGame& game) {
    std::array<bool, 4> lit{};
    for (std::size_t place = 0; place < lit.size(); ++place) {
        lit.at(place) = game.count(std::format("#step-{}.lit", arrows.at(place))) == 1;
    }
    return lit;
}

// Presses a card near this beat of the music, and gives the verdict.
std::string verdict_at(double beat, double seconds_from_beat) {
    PlayedGame play({.enemy = &enemies::dance_machine});
    play.skip(0.5);
    play.press_at(play.beat(beat - 1.5), "card-0");
    play.press_at(play.beat(beat) + seconds_from_beat, "card-0");
    CHECK(play.game.problems.empty());
    return play.game.text_of("verdict");
}

// The time at which the element shows. Nothing after 2 seconds.
std::optional<double> time_of(PlayedGame& play, std::string_view id) {
    const double end = play.now() + 2.0;
    while (!play.game.shows(id)) {
        if (play.now() > end) {
            return std::nullopt;
        }
        play.run_frame();
    }
    return play.now();
}

void end_turn(PlayedGame& play) {
    play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
    play.skip(4.0);
}

// Hits two times in each turn. At 6 of its 12 health it wakes up.
constexpr std::array<EnemyAction, 1> two_hits{{{.damage = 6, .hits = 2}}};
constexpr Enemy small_sleeper{
    .id = "oldest_machine",
    .health = 12,
    .actions = two_hits,
    .awake_damage = 3,
};

} // namespace

TEST_CASE("each enemy has its name, and only the dance machine has arrows") {
    constexpr std::array<std::string_view, 3> names{
        "Claw machine",
        "Dance machine",
        "The oldest machine",
    };
    for (std::size_t place = 0; place < names.size(); ++place) {
        const Enemy& enemy = enemies::all.at(place);
        const TestGame game({.seed = 7, .start_with_fight = true, .enemy = &enemy});
        REQUIRE(game.update());
        const bool dances = enemy.lights_two_beats;
        CHECK(game.text_of("enemy-name") == names.at(place));
        CHECK(game.count(".machine") == 1);
        CHECK(game.count(".step") == (dances ? 4 : 0));
        CHECK(game.shows("arrows-help") == dances);
        CHECK(game.problems.empty());
    }
}

TEST_CASE("the arrows show the two lit beats before the player acts, and other ones in the next "
          "turn") {
    PlayedGame play({.enemy = &enemies::dance_machine});
    play.skip(1.0);
    CHECK(play.game.count(".step.lit") == 2);
    const std::array<bool, 4> first = lit_arrows(play.game);
    end_turn(play);
    CHECK(play.game.count(".step.lit") == 2);
    CHECK(lit_arrows(play.game) != first);
}

TEST_CASE("only a press near a lit arrow is on the beat, up to 0.1 s before and after it") {
    PlayedGame look({.enemy = &enemies::dance_machine});
    const std::array<bool, 4> lit = lit_arrows(look.game);
    // Beat 8 is the first one of a bar, so a press before it is in the bar before.
    for (std::size_t place = 0; place < lit.size(); ++place) {
        const double beat = 8.0 + static_cast<double>(place);
        const std::string_view expected = lit.at(place) ? "On the beat!" : "Dark arrow";
        CHECK(verdict_at(beat, -0.09) == expected);
        CHECK(verdict_at(beat, 0.09) == expected);
        CHECK(verdict_at(beat, 0.12) == "Missed");
    }
}

TEST_CASE("a press on a dark arrow gives no bonus and turns the lamps off") {
    PlayedGame play({.enemy = &enemies::dance_machine});
    const std::array<bool, 4> lit = lit_arrows(play.game);
    play.skip(0.5);
    const auto play_at = [&](bool on_lit) {
        double beat = std::ceil((play.now() - play.first_beat()) / 0.5) + 1.0;
        while (lit.at(static_cast<std::size_t>(beat) % 4) != on_lit) {
            beat += 1.0;
        }
        play.press_at(play.now() + 0.05, "card-0");
        play.press_at(play.beat(beat), "card-0");
        play.skip(0.6);
    };
    play_at(true);
    CHECK(play.game.text_of("enemy-health") == "61 / 70");
    CHECK(play.game.count(".lamp.on") == 1);
    play_at(false);
    CHECK(play.game.text_of("enemy-health") == "55 / 70");
    CHECK(play.game.count(".lamp.on") == 0);
}

TEST_CASE("the level always gives the bonus on each arrow, also with no sound") {
    PlayedGame play({
        .settings = {{.beat_level = BeatLevel::always}},
        .enemy = &enemies::dance_machine,
    });
    play.skip(0.5);
    CHECK(!play.game.shows("arrows-help"));
    for (const double beat : {4.0, 5.0, 6.0}) {
        play.press_at(play.beat(beat) - 0.3, "card-0");
        play.press_at(play.beat(beat), "card-0");
        CHECK(play.game.text_of("verdict") == "On the beat!");
    }
    const TestGame silent({
        .seed = 7,
        .start_with_fight = true,
        .settings = {{.beat_level = BeatLevel::always}},
        .enemy = &enemies::dance_machine,
    });
    REQUIRE(silent.update());
    silent.click("card-0");
    REQUIRE(silent.update());
    silent.click("card-0");
    REQUIRE(silent.update());
    CHECK(silent.text_of("verdict") == "On the beat!");
}

TEST_CASE("with Metronome before it, a card on a dark arrow has its bonus") {
    PlayedGame play({
        .cards = {"metronome", "quick_jab", "quick_jab"},
        .enemy = &enemies::dance_machine,
    });
    const std::array<bool, 4> lit = lit_arrows(play.game);
    std::size_t dark = 0;
    while (lit.at(dark)) {
        ++dark;
    }
    play.skip(0.5);
    play.press_at(play.beat(3.5), "card-0");
    play.press_at(play.beat(4.5), "card-0");
    play.press_at(play.beat(6.5), "card-0");
    play.press_at(play.beat(8.0 + static_cast<double>(dark)), "card-0");
    CHECK(play.game.text_of("verdict") == "On the beat!");
}

TEST_CASE("each mark that runs to the ring shows the arrow of its beat, and if it is lit") {
    PlayedGame play({.enemy = &enemies::dance_machine});
    const std::array<bool, 4> lit = lit_arrows(play.game);
    for (const int beat : {2, 3, 4, 5}) {
        play.run_to(play.beat(beat) + 0.1);
        const auto now = static_cast<std::size_t>(beat) % 4;
        CHECK(play.game.count(".step.now") == 1);
        CHECK(play.game.count(std::format("#step-{}.now", arrows.at(now))) == 1);
        // The marks 0 and 1 are the next beat on the two sides.
        for (std::size_t mark = 0; mark < 8; ++mark) {
            const std::size_t place = (now + 1 + (mark / 2)) % 4;
            const std::string id = std::format("#mark-{}", mark);
            CHECK(play.game.count(id + (lit.at(place) ? ".lit" : ".dark")) == 1);
            CHECK(play.game.count(std::format("{} .arrow.{}", id, arrows.at(place))) == 1);
        }
    }
    CHECK(play.game.problems.empty());
}

TEST_CASE("the marks against the other enemies are all lit and have no arrow") {
    for (const Enemy* const enemy : {&enemies::claw_machine, &enemies::oldest_machine}) {
        PlayedGame play({.enemy = enemy});
        play.skip(1.0);
        CHECK(play.game.count(".mark.lit") == 8);
        CHECK(play.game.count(".arrow") == 0);
    }
}

// The hits of the enemy.

namespace {

void check_two_hits(double delay) {
    PlayedGame play({.output_delay = delay, .enemy = &small_sleeper});
    play.run(1.3);
    CHECK(play.game.text_of("next-hits") == "Next: 6 damage × 2");
    CHECK(!play.game.shows("next"));
    play.press_at(play.now(), "end-turn");
    const std::optional<double> first = time_of(play, "player-hit-0");
    REQUIRE(first.has_value());
    CHECK(play.game.text_of("player-hit-0") == "-6");
    CHECK(!play.game.shows("player-hit-1"));
    CHECK(play.game.text_of("player-health") == "44 / 50");
    CHECK(play.game.count(".machine.jumps") == 1);
    play.run_to(*first + 0.4);
    CHECK(play.game.count(".machine.jumps") == 0);
    CHECK(play.game.text_of("player-health") == "44 / 50");
    const std::optional<double> second = time_of(play, "player-hit-1");
    REQUIRE(second.has_value());
    CHECK(play.game.text_of("player-hit-1") == "-6");
    // With a long delay, the sound is over in the mixer before the player hears it.
    CHECK((delay > 0.5 || play.game.playing("enemy_hit") >= 1));
    CHECK(play.game.text_of("player-health") == "38 / 50");
    CHECK(play.game.count(".machine.jumps") == 1);
    CHECK(std::abs(*second - *first - PlayedGame::seconds_in_a_beat) < 0.02);
    const double beats = (*first - play.first_beat()) / PlayedGame::seconds_in_a_beat;
    CHECK((beats - std::floor(beats + 0.01)) * PlayedGame::seconds_in_a_beat < 0.021);
    play.skip(2.0);
    CHECK(play.game.count(".card") == 5);
    CHECK(play.game.problems.empty());
}

} // namespace

TEST_CASE("two hits of the enemy each have their beat, their sound and their number") {
    for (const double delay : {0.0, 0.2, 0.6}) {
        check_two_hits(delay);
    }
}

TEST_CASE("the block goes down with each hit of the enemy") {
    PlayedGame play({.cards = {"coin_shield", "side_step"}, .enemy = &small_sleeper});
    play.run(1.0);
    play.play_card("card-0", false);
    play.play_card("card-0", false);
    CHECK(play.game.text_of("block") == "8");
    play.press_at(play.now(), "end-turn");
    REQUIRE(time_of(play, "player-blocked-0").has_value());
    CHECK(play.game.text_of("player-health") == "50 / 50");
    CHECK(play.game.text_of("block") == "2");
    REQUIRE(time_of(play, "player-hit-1").has_value());
    CHECK(play.game.text_of("player-hit-1") == "-4");
    CHECK(play.game.text_of("block") == "0");
}

TEST_CASE("with no music, or a device that takes no sound any more, both hits come too") {
    const TestGame game({.seed = 7, .start_with_fight = true, .enemy = &small_sleeper});
    REQUIRE(game.update());
    game.click("end-turn");
    const auto wait = [&](int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            REQUIRE(game.update());
        }
    };
    wait(36);
    CHECK(game.text_of("player-health") == "44 / 50");
    wait(30);
    CHECK(game.text_of("player-health") == "38 / 50");
    wait(60);
    CHECK(game.count(".card") == 5);

    PlayedGame play({.enemy = &small_sleeper});
    play.skip(1.0);
    play.press_at(play.now(), "end-turn");
    for (int frame = 0; frame < 300; ++frame) {
        play.run_silent_frame();
    }
    CHECK(play.game.text_of("player-health") == "38 / 50");
    CHECK(play.game.count(".card") == 5);
}

TEST_CASE("the player can lose with the first of two hits") {
    PlayedGame play({.enemy = &small_sleeper});
    play.skip(1.0);
    for (int turns = 0; turns < 4; ++turns) {
        end_turn(play);
    }
    REQUIRE(play.game.text_of("player-health") == "2 / 50");
    play.press_at(play.now(), "end-turn");
    REQUIRE(time_of(play, "player-hit-0").has_value());
    CHECK(play.game.text_of("player-hit-0") == "-2");
    play.skip(3.0);
    CHECK(play.game.text_of("player-health") == "0 / 50");
    CHECK(play.game.shows("lost"));
    CHECK(play.game.problems.empty());
}

TEST_CASE("the dance machine blocks with one sound and no number") {
    PlayedGame play({.enemy = &enemies::dance_machine});
    play.skip(1.0);
    end_turn(play);
    CHECK(play.game.text_of("next-block") == "Next: block 8");
    CHECK(play.game.text_of("player-health") == "36 / 50");
    end_turn(play);
    CHECK(play.game.text_of("player-health") == "36 / 50");
    CHECK(play.game.text_of("enemy-block") == "Block 8");
    CHECK(play.game.text_of("next-hits") == "Next: 8 damage × 2");
    CHECK(play.game.problems.empty());
}

// The oldest machine.

namespace {

void check_waking(double delay) {
    PlayedGame play({.output_delay = delay, .enemy = &small_sleeper});
    play.run(3.0);
    CHECK(play.game.shows("asleep"));
    play.press_at(play.now(), "card-0");
    // The hit waits for the next quarter of a beat.
    play.press_at(play.next_beat() + 0.14, "card-0");
    CHECK(play.game.count(".machine.awake") == 0);
    CHECK(play.game.text_of("next-hits") == "Next: 6 damage × 2");
    REQUIRE(time_of(play, "enemy-hit-0").has_value());
    CHECK(play.game.text_of("enemy-health") == "6 / 12");
    CHECK(play.game.count(".machine.awake") == 1);
    CHECK(!play.game.shows("asleep"));
    CHECK(play.game.text_of("wakes") == "It wakes up!");
    // The sign is where the name is.
    CHECK(!play.game.shows("enemy-name"));
    CHECK(play.game.text_of("next-hits") == "Next: 9 damage × 2");
    play.skip(2.0);
    CHECK(!play.game.shows("wakes"));
    CHECK(play.game.shows("enemy-name"));
    CHECK(play.game.count(".machine.awake") == 1);
    CHECK(play.game.problems.empty());
}

} // namespace

TEST_CASE("the oldest machine wakes up when the player hears the hit, and then plans more damage") {
    for (const double delay : {0.0, 0.3}) {
        check_waking(delay);
    }
}

namespace {

// Wakes the small enemy and leaves it with 6 health.
void wake(PlayedGame& play) {
    play.skip(3.0);
    play.press_at(play.now(), "card-0");
    play.press_at(play.next_beat() + 0.14, "card-0");
    REQUIRE(time_of(play, "enemy-hit-0").has_value());
}

} // namespace

TEST_CASE("the music goes to its second part at the next bar after the enemy wakes up") {
    PlayedGame play({.enemy = &small_sleeper});
    wake(play);
    CHECK(play.section() == "battle");
    double changed = 0.0;
    for (int frame = 0; frame < 130 && changed == 0.0; ++frame) {
        play.run_frame();
        changed = play.section() == "battle_awake" ? play.now() : 0.0;
    }
    REQUIRE(changed > 0.0);
    const double bars = (changed - play.first_beat()) / PlayedGame::seconds_in_a_beat / 4.0;
    CHECK(bars - std::floor(bars + 0.01) < 0.02);
    // The part has 32 beats, and it repeats.
    play.skip(17.0);
    CHECK(play.section() == "battle_awake");
    CHECK(play.layers().size() == 1);
    // The lamps turn its layers on too.
    for (std::size_t cards = 0; cards < 2; ++cards) {
        end_turn(play);
    }
    CHECK(play.section() == "battle_awake");
    CHECK(play.game.problems.empty());
}

TEST_CASE("the second part of the music has the layers of the lamps") {
    constexpr Enemy strong{
        .id = "oldest_machine",
        .health = 60,
        .actions = two_hits,
        .awake_damage = 3,
    };
    PlayedGame play({
        .cards = {"final_round", "side_step", "side_step", "side_step", "side_step"},
        .enemy = &strong,
    });
    play.skip(3.6);
    play.play_card("card-0", true);
    play.skip(3.0);
    REQUIRE(play.section() == "battle_awake");
    CHECK(play.layers().size() == 2);
    play.play_card("card-0", true);
    play.play_card("card-0", true);
    play.skip(1.0);
    CHECK(play.layers().size() == 4);
    play.play_card("card-0", false);
    play.skip(1.2);
    CHECK(play.layers().size() == 1);
    CHECK(play.game.problems.empty());
}

TEST_CASE("after the second part come the music of the end and, with Play again, the fill") {
    PlayedGame play({.enemy = &small_sleeper});
    wake(play);
    play.skip(3.0);
    REQUIRE(play.section() == "battle_awake");
    play.press_at(play.now(), "card-0");
    play.press_at(play.now() + 0.1, "card-0");
    play.skip(2.6);
    CHECK(play.section() == "end");
    REQUIRE(play.game.shows("won"));
    play.press_at(play.now(), "play-again");
    // It waits for the next beat.
    play.run(0.6);
    CHECK(play.section() == "fill");
    // The new enemy sleeps again.
    CHECK(play.game.shows("asleep"));
    CHECK(play.game.text_of("next-hits") == "Next: 6 damage × 2");
    play.skip(2.5);
    CHECK(play.section() == "battle");
    CHECK(play.game.problems.empty());
}

// The second card wins before the player hears the hit of the first one.
TEST_CASE("an enemy that wakes up and loses at once does not take away the music of the end") {
    PlayedGame play({.output_delay = 0.3, .enemy = &small_sleeper});
    play.skip(3.0);
    for (int cards = 0; cards < 2; ++cards) {
        play.press_at(play.now() + PlayedGame::frame_seconds, "card-0");
        play.press_at(play.now() + PlayedGame::frame_seconds, "card-0");
    }
    CHECK(play.game.text_of("enemy-health") == "12 / 12");
    play.skip(3.0);
    CHECK(play.section() == "end");
    CHECK(play.game.shows("won"));
    play.skip(3.0);
    CHECK(play.section() == "end");
    CHECK(play.game.problems.empty());
}
