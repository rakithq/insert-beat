// The 20 cards on the screen: their texts, a full hand, many hits, and the signs
// of what works for a longer time.
#include "game/settings.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using insert_beat::game::BeatLevel;
using insert_beat::rules::Enemy;
using insert_beat::rules::EnemyAction;
using insert_beat::test::check_texts_of_card;
using insert_beat::test::check_texts_of_hand;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;
using insert_beat::test::TestGameOptions;

namespace cards = insert_beat::rules::cards;

namespace {

using Names = std::vector<std::string_view>;

// A fight with these cards. Each card is on the beat when `on_beat` is true.
TestGameOptions with_cards(Names names, bool on_beat = false) {
    TestGameOptions options;
    options.start_with_fight = true;
    options.cards = std::move(names);
    options.settings = insert_beat::game::Settings{};
    if (on_beat) {
        options.settings->beat_level = BeatLevel::always;
    }
    return options;
}

void play(const TestGame& game, std::string_view id) {
    game.click(id);
    REQUIRE(game.update());
    game.click(id);
    REQUIRE(game.update());
}

void wait(const TestGame& game, float seconds) {
    const auto frames = static_cast<int>(std::ceil(seconds * 60.0F));
    for (int frame = 0; frame < frames; ++frame) {
        REQUIRE(game.update());
    }
}

constexpr float enemy_time = 4.0F;

// `count` names from the table of all cards, from this place on. After the last
// one comes the first one.
Names some_cards(std::size_t from, std::size_t count) {
    Names names;
    for (std::size_t place = from; place < from + count; ++place) {
        names.emplace_back(cards::all.at(place % cards::all.size()).id);
    }
    return names;
}

// Each Drum fill on the beat costs nothing in the end and makes the hand one card
// larger, so the hand then has `count` cards of `names`.
Names behind_drum_fills(std::size_t fills, const Names& names) {
    Names pack(fills, "drum_fill");
    pack.insert(pack.end(), names.begin(), names.end());
    return pack;
}

} // namespace

TEST_CASE("each card shows its texts with its numbers") {
    const std::array<std::pair<std::string_view, std::string_view>, 20> texts{
        {
            {"quick_jab", "1 Quick jab 6 damage On the beat +3 damage"},
            {"button_mash", "1 Button mash 2 damage × 3 On the beat +1 time"},
            {"double_tap", "1 Double tap 4 damage × 2 On the beat +1 each time"},
            {"combo_starter", "1 Combo starter 5 damage On the beat Draw 1 card"},
            {"token_toss", "0 Token toss 4 damage On the beat +3 damage"},
            {"heavy_kick", "2 Heavy kick 13 damage On the beat +6 damage"},
            {"laser", "2 Laser 10 damage through block On the beat +4 damage"},
            {"final_round", "3 Final round 20 damage On the beat +10 damage"},
            {"coin_shield", "1 Coin shield Block 5 On the beat +3 block"},
            {"side_step", "0 Side step Block 3 On the beat +2 block"},
            {"screen_saver", "1 Screen saver Block 6 On the beat Draw 1 card"},
            {"tilt_guard", "2 Tilt guard Block 12 On the beat +5 block"},
            {"extra_life", "1 Extra life Get 4 health, once On the beat +3 health"},
            {"metronome", "0 Metronome Next card is on the beat On the beat Draw 1 card"},
            {"drum_fill", "1 Drum fill Draw 2 cards On the beat +1 energy"},
            {"remix", "1 Remix Get a new hand On the beat Draw 1 more"},
            {"hold_the_note", "1 Hold the note Lamps stay on this turn On the beat Block 4"},
            {"high_score", "2 High score Attacks do 2 more damage On the beat +1 damage"},
            {"bass_boost", "2 Bass boost Cards on the beat hit for 2 On the beat +1 damage"},
            {"neon_glow", "1 Neon glow Block 2 each turn On the beat +1 block"},
        },
    };
    for (const auto& [name, text] : texts) {
        const TestGame game(with_cards({name}));
        REQUIRE(game.update());
        CHECK(game.text_of("card-0") == text);
        CHECK(game.count(std::format("#card-0.{}", name)) == 1);
        CHECK(game.problems.empty());
    }
}

TEST_CASE("the texts of all 20 cards fit in the card, in each size of the hand") {
    for (std::size_t from = 0; from < cards::all.size(); from += 4) {
        const TestGame five(with_cards(some_cards(from, 5)));
        REQUIRE(five.update());
        check_texts_of_hand(five, 5);

        const TestGame game(with_cards(behind_drum_fills(3, some_cards(from, 8)), true));
        REQUIRE(game.update());
        for (const int cards : {6, 7}) {
            play(game, "card-0");
            wait(game, 0.3F);
            check_texts_of_hand(game, cards);
        }
        // From 8 cards on, only the card under the mouse has all its texts.
        play(game, "card-0");
        REQUIRE(game.count(".card") == 8);
        for (int place = 0; place < 8; ++place) {
            game.point_at(std::format("card-{}", place));
            wait(game, 0.3F);
            check_texts_of_card(game, place);
        }
        CHECK(game.problems.empty());
    }
}

namespace {

// A new fight with 10 cards in the hand.
TestGameOptions with_full_hand(std::size_t from = 0) {
    return with_cards(behind_drum_fills(5, some_cards(from, 10)), true);
}

void go_to_full_hand(const TestGame& game) {
    REQUIRE(game.update());
    for (int fills = 0; fills < 5; ++fills) {
        play(game, "card-0");
    }
    wait(game, 0.3F);
    REQUIRE(game.count(".card") == 10);
}

} // namespace

TEST_CASE("in a hand of 10, each card shows its energy, picture and name") {
    for (const std::size_t from : {std::size_t{0}, std::size_t{10}}) {
        const TestGame game(with_full_hand(from));
        go_to_full_hand(game);
        // The mouse is on no card, and the focus of the mouse makes no card wide.
        CHECK(rkui_pointer_move(game.game->ui(), 5.0F, 5.0F, nullptr) == RKUI_OK);
        CHECK(rkui_set_focus(game.game->ui(), 0) == RKUI_OK);
        wait(game, 0.3F);
        float left = game.box_of("block").x + game.box_of("block").width;
        for (int place = 0; place < 10; ++place) {
            const rkui_rect card = game.box_of(std::format("card-{}", place));
            const auto name = game.layout_of(std::format("name-{}", place));
            CHECK(card.x >= left);
            left = card.x + card.width;
            CHECK(name.scroll_width <= name.border_box.width + 0.5F);
            CHECK(name.border_box.y + name.border_box.height <= card.y + card.height);
            CHECK(game.count(std::format("#card-{} .cost", place)) == 1);
        }
        CHECK(left <= game.box_of("end-turn").x);
    }
}

TEST_CASE("in a hand of 10, the card under the mouse is wide, and the mouse can play each card") {
    for (int place = 0; place < 10; ++place) {
        const std::string id = std::format("card-{}", place);
        const TestGame game(with_full_hand());
        go_to_full_hand(game);
        const TestGame::Point middle = game.middle_of(id);
        CHECK(rkui_pointer_move(game.game->ui(), middle.x, middle.y, nullptr) == RKUI_OK);
        wait(game, 0.3F);
        check_texts_of_card(game, place);
        const rkui_rect wide = game.box_of(id);
        // It hides nothing beside the hand.
        CHECK(wide.x >= game.box_of("block").x + game.box_of("block").width);
        CHECK(wide.x + wide.width <= game.box_of("end-turn").x);
        // Two clicks at one place are for one card, although it gets wider.
        game.click_at(middle);
        wait(game, 0.3F);
        CHECK(game.count(".chosen #" + id) == 1);
        check_texts_of_card(game, place);
        const auto state = [&game] {
            return std::format("{} cards, {} lights and {}", game.count(".card"),
                               game.count(".light.on"), game.shows("more-energy"));
        };
        const std::string before = state();
        game.click_at(middle);
        REQUIRE(game.update());
        CHECK(game.count(".chosen") == 0);
        CHECK(state() != before);
        CHECK(game.problems.empty());
    }
}

TEST_CASE("a player with no mouse can go to each card of a hand of 10") {
    const TestGame game(with_full_hand());
    go_to_full_hand(game);
    CHECK(rkui_pointer_move(game.game->ui(), 5.0F, 5.0F, nullptr) == RKUI_OK);
    const auto go = [&](rkui_nav_direction direction) {
        CHECK(rkui_navigate(game.game->ui(), direction, nullptr) == RKUI_OK);
        wait(game, 0.3F);
    };
    // The focus can be at any card after the plays with the mouse.
    for (int steps = 0; steps < 10 && game.focus() != "card-0"; ++steps) {
        go(RKUI_NAV_LEFT);
    }
    REQUIRE(game.focus() == "card-0");
    // The cards of this hand cost 3 energy or less, and the player has more.
    for (int place = 0; place < 10; ++place) {
        const std::string id = std::format("card-{}", place);
        CHECK(game.focus() == id);
        check_texts_of_card(game, place);
        go(RKUI_NAV_RIGHT);
    }
    CHECK(game.focus() == "end-turn");
    for (int place = 9; place >= 0; --place) {
        go(RKUI_NAV_LEFT);
        CHECK(game.focus() == std::format("card-{}", place));
    }
    go(RKUI_NAV_DOWN);
    CHECK(game.focus() == "end-turn");
}

TEST_CASE("energy over 3 shows next to the three lights") {
    // The fourth card on the beat is the overdrive: Drum fill gives 2 energy.
    const TestGame game(with_cards(Names(8, "drum_fill"), true));
    REQUIRE(game.update());
    CHECK(!game.shows("more-energy"));
    for (int cards = 0; cards < 3; ++cards) {
        play(game, "card-0");
        CHECK(game.count(".light.on") == 3);
        CHECK(!game.shows("more-energy"));
    }
    play(game, "card-0");
    CHECK(game.count(".light.on") == 3);
    CHECK(game.text_of("more-energy") == "+1");
    const rkui_rect more = game.box_of("more-energy");
    CHECK(more.x + more.width <= game.box_of("card-0").x);
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.count(".light.on") == 3);
    CHECK(!game.shows("more-energy"));
}

TEST_CASE("the hits of a card show one after another, and the health goes down with each") {
    const TestGame game(with_cards({"button_mash"}));
    REQUIRE(game.update());
    play(game, "card-0");
    std::string healths;
    std::string last;
    for (int frame = 0; frame < 40; ++frame) {
        const std::string health = game.text_of("enemy-health");
        if (health != last) {
            healths += std::format("{} after {} numbers, ", health, game.count(".at-enemy p"));
            last = health;
        }
        REQUIRE(game.update());
    }
    CHECK(healths == "48 / 50 after 1 numbers, 46 / 50 after 2 numbers, 44 / 50 after 3 numbers, ");
}

TEST_CASE("the player hears each hit of a card on its own quarter of a beat") {
    for (const double delay : {0.0, 0.03, 0.2}) {
        PlayedGame play({.output_delay = delay, .cards = {"button_mash"}});
        play.skip(1.0);
        play.press_at(play.beat(4.0) + 0.15, "card-0");
        play.press_at(play.beat(6.0) + 0.15, "card-0");
        std::vector<double> times;
        std::string last = play.game.text_of("enemy-health");
        const double end = play.now() + 1.5;
        while (play.now() < end) {
            play.run_frame();
            if (const std::string health = play.game.text_of("enemy-health"); health != last) {
                times.push_back((play.now() - play.first_beat()) / PlayedGame::seconds_in_a_beat);
                last = health;
            }
        }
        CHECK(last == "44 / 50");
        REQUIRE(times.size() == 3);
        // The press is 0.3 beats after a beat. The sound cannot come sooner than
        // the delay of the device, and it waits for the next quarter.
        const double soonest = 6.3 + (delay / PlayedGame::seconds_in_a_beat);
        const double first = std::ceil(soonest * 4.0) / 4.0;
        for (std::size_t hit = 0; hit < times.size(); ++hit) {
            const double heard = first + (0.25 * static_cast<double>(hit));
            CHECK(times[hit] >= heard - 0.01);
            CHECK(times[hit] <= heard + 0.05);
        }
        CHECK(play.game.problems.empty());
    }
}

TEST_CASE("Bass boost shows its sign, and its hit comes after the hits of a card on the beat") {
    const TestGame game(with_cards({"bass_boost", "quick_jab"}, true));
    REQUIRE(game.update());
    play(game, "card-0");
    wait(game, 1.0F);
    CHECK(game.text_of("effect-of-bass_boost") == "Bass boost 3 damage on the beat");
    CHECK(game.text_of("enemy-health") == "50 / 50");
    play(game, "card-0");
    CHECK(game.text_of("enemy-health") == "41 / 50");
    CHECK(game.count(".at-enemy .from-bass p") == 0);
    wait(game, 0.2F);
    CHECK(game.text_of("enemy-health") == "38 / 50");
    CHECK(game.count(".at-enemy .from-bass p") == 1);
    CHECK(game.problems.empty());
}

TEST_CASE("High score shows its sign, and the texts of the attacks have its damage") {
    const TestGame game(
        with_cards({"high_score", "button_mash", "quick_jab", "coin_shield", "laser"}));
    REQUIRE(game.update());
    CHECK(!game.shows("effect-of-high_score"));
    play(game, "card-0");
    CHECK(game.text_of("effect-of-high_score") == "High score +2 damage");
    CHECK(game.text_of("effect-0") == "4 damage × 3");
    CHECK(game.text_of("effect-1") == "8 damage");
    CHECK(game.text_of("effect-2") == "Block 5");
    CHECK(game.text_of("effect-3") == "12 damage through block");
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.shows("effect-of-high_score"));
    CHECK(game.problems.empty());
}

TEST_CASE("two power cards of one kind have one sign with the sum") {
    const TestGame game(with_cards({"neon_glow", "neon_glow", "hold_the_note"}));
    REQUIRE(game.update());
    play(game, "card-0");
    play(game, "card-0");
    play(game, "card-0");
    CHECK(game.count(".active") == 2);
    CHECK(game.text_of("effect-of-neon_glow") == "Neon glow Block 4 each turn");
    CHECK(game.text_of("effect-of-hold_the_note") == "Hold the note Lamps stay on");
    CHECK(game.text_of("block") == "0");
    game.click("end-turn");
    wait(game, enemy_time);
    // Hold the note is for one turn, and Neon glow is for the fight.
    CHECK(!game.shows("effect-of-hold_the_note"));
    CHECK(game.text_of("effect-of-neon_glow") == "Neon glow Block 4 each turn");
    CHECK(game.text_of("block") == "4");
    CHECK(game.problems.empty());
}

TEST_CASE("the player sees the health that Extra life gives") {
    const TestGame game(with_cards({"extra_life"}));
    REQUIRE(game.update());
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.text_of("player-health") == "43 / 50");
    play(game, "card-0");
    CHECK(game.text_of("player-health") == "47 / 50");
    CHECK(game.text_of("new-health-0") == "+4");
    // It leaves the fight.
    CHECK(game.text_of("cards-left") == "0");
    wait(game, 1.5F);
    CHECK(!game.shows("new-health-0"));
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.count(".card") == 0);
    CHECK(game.problems.empty());
}

TEST_CASE("the block of an enemy shows, and a hit takes it away first") {
    static constexpr std::array<EnemyAction, 1> actions{{{.damage = 0, .block = 8}}};
    static constexpr Enemy guard{.id = "claw_machine", .health = 40, .actions = actions};
    TestGameOptions options =
        with_cards({"quick_jab", "laser", "button_mash", "button_mash", "coin_shield"});
    options.enemy = &guard;
    const TestGame game(std::move(options));
    REQUIRE(game.update());
    CHECK(game.text_of("next-block") == "Next: block 8");
    CHECK(!game.shows("next"));
    CHECK(!game.shows("enemy-block"));
    CHECK(game.text_of("enemy-health") == "40 / 40");
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(!game.shows("player-hit-0"));
    CHECK(game.text_of("enemy-block") == "Block 8");
    const auto play_card = [&](std::string_view name) {
        play(game, game.first(std::format(".card.{}", name)));
    };
    play_card("quick_jab");
    CHECK(game.text_of("enemy-block") == "Block 2");
    CHECK(game.text_of("enemy-health") == "40 / 40");
    CHECK(game.text_of("enemy-blocked-0") == "Blocked");
    play_card("laser");
    CHECK(game.text_of("enemy-block") == "Block 2");
    CHECK(game.text_of("enemy-health") == "30 / 40");
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.text_of("enemy-block") == "Block 8");
    CHECK(game.problems.empty());
}

TEST_CASE("the enemy waits until the player heard all hits of the last card") {
    const TestGame game(with_cards({"button_mash"}));
    REQUIRE(game.update());
    play(game, "card-0");
    game.click("end-turn");
    REQUIRE(game.update());
    CHECK(game.text_of("enemy-health") == "48 / 50");
    wait(game, 0.4F);
    CHECK(game.text_of("enemy-health") == "44 / 50");
    CHECK(game.text_of("player-health") == "50 / 50");
    wait(game, enemy_time);
    CHECK(game.text_of("player-health") == "43 / 50");
}

TEST_CASE("Hold the note keeps the lamps on after a miss") {
    PlayedGame play({.cards = {"side_step", "side_step", "hold_the_note", "side_step"}});
    play.skip(3.6);
    play.play_card("card-0", true);
    play.play_card("card-0", true);
    CHECK(play.game.count(".lamp.on") == 2);
    play.play_card("card-0", false);
    CHECK(play.game.text_of("verdict") == "Missed");
    CHECK(play.game.count(".lamp.on") == 2);
    play.play_card("card-0", false);
    CHECK(play.game.text_of("verdict") == "Missed");
    CHECK(play.game.count(".lamp.on") == 2);
    CHECK(play.game.problems.empty());
}

TEST_CASE("Play again uses the same pack in the same order") {
    TestGameOptions options = with_cards({"laser", "final_round", "remix"});
    options.enemy = &insert_beat::rules::enemies::claw_machine;
    const TestGame game(options);
    REQUIRE(game.update());
    for (int turns = 0; turns < 8; ++turns) {
        game.click("end-turn");
        wait(game, enemy_time);
    }
    REQUIRE(game.shows("lost"));
    game.click("play-again");
    wait(game, 0.5F);
    CHECK(game.count(".card") == 3);
    CHECK(game.count("#card-0.laser") == 1);
    CHECK(game.count("#card-1.final_round") == 1);
    CHECK(game.count("#card-2.remix") == 1);
    CHECK(game.problems.empty());
}
