#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <cmath>
#include <string>
#include <string_view>

using insert_beat::rules::enemies::claw_machine;
using insert_beat::test::TestGame;

// The hand of seed 7: Quick jab, Quick jab, Coin shield, Coin shield, Quick jab.
// tests/rules/fight_tests.cpp has the full fight of this seed.

TEST_CASE("Play opens a fight that shows its state and the next action") {
    TestGame game;
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("play");
    REQUIRE(game.update());
    // The story comes first.
    game.click("go-on");
    REQUIRE(game.update());
    REQUIRE(game.shows("end-turn"));
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(game.text_of("enemy-health") == "50 / 50");
    CHECK(game.count(".light.on") == 3);
    CHECK(game.text_of("block") == "0");
    CHECK(game.text_of("cards-left") == "5");
    CHECK(game.text_of("next") == "Next: 7 damage");
    CHECK(!game.shows("next-grab"));
    CHECK(game.count(".card") == 5);
    CHECK(game.problems.empty());
}

TEST_CASE("the hand shows the cards of the fight with their name, energy and effect") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.text_of("card-0") == "1 Quick jab 6 damage On the beat +3 damage");
    CHECK(game.text_of("card-1") == "1 Quick jab 6 damage On the beat +3 damage");
    CHECK(game.text_of("card-2") == "1 Coin shield Block 5 On the beat +3 block");
    CHECK(game.text_of("card-3") == "1 Coin shield Block 5 On the beat +3 block");
    CHECK(game.text_of("card-4") == "1 Quick jab 6 damage On the beat +3 damage");
    CHECK(game.problems.empty());
}

TEST_CASE("the first press chooses a card, and the second press plays it") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("card-1");
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 1);
    CHECK(game.count(".chosen #card-1") == 1);
    CHECK(game.text_of("enemy-health") == "50 / 50");
    game.click("card-1");
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 0);
    CHECK(game.text_of("enemy-health") == "44 / 50");
    CHECK(game.count(".light.on") == 2);
    CHECK(game.count(".card") == 4);
    CHECK(game.text_of("card-1") == "1 Coin shield Block 5 On the beat +3 block");
    CHECK(game.problems.empty());
}

TEST_CASE("a press on another card chooses that one and plays nothing") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("card-0");
    REQUIRE(game.update());
    game.click("card-2");
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 1);
    CHECK(game.count(".chosen #card-2") == 1);
    CHECK(game.count(".card") == 5);
    game.click("card-2");
    REQUIRE(game.update());
    CHECK(game.text_of("block") == "5");
    CHECK(game.text_of("enemy-health") == "50 / 50");
}

// The press plays the card, not the release: the beat needs the time of the
// press.
TEST_CASE("a card reacts when the button goes down, and the release does nothing") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.point_at("card-0");
    game.button(true);
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 1);
    game.button(false);
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 1);
    CHECK(game.count(".card") == 5);
    game.button(true);
    REQUIRE(game.update());
    CHECK(game.count(".card") == 4);
    CHECK(game.count(".chosen") == 0);
    game.button(false);
    REQUIRE(game.update());
    CHECK(game.count(".card") == 4);
    CHECK(game.count(".chosen") == 0);
}

namespace {

// Presses the element two times: the first press chooses a card, the second one
// plays it.
void press_twice(const TestGame& game, std::string_view id) {
    game.click(id);
    REQUIRE(game.update());
    game.click(id);
    REQUIRE(game.update());
}

// Runs the game for this time.
void wait(const TestGame& game, float seconds) {
    const auto frames = static_cast<int>(std::ceil(seconds * 60.0F));
    for (int frame = 0; frame < frames; ++frame) {
        REQUIRE(game.update());
    }
}

// More than all steps of the enemy.
constexpr float enemy_time = 4.0F;

} // namespace

TEST_CASE("a card that costs more than the energy that is left cannot be chosen, and shows it") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.count(".costly") == 0);
    for (int cards = 0; cards < 3; ++cards) {
        press_twice(game, "card-0");
    }
    CHECK(game.count(".light.on") == 0);
    CHECK(game.count(".card") == 2);
    CHECK(game.count(".card.costly") == 2);
    press_twice(game, "card-0");
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count(".card") == 2);
}

TEST_CASE("the enemy acts in steps after End turn, and then the player has a new turn") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_twice(game, "card-2");
    game.click("end-turn");
    REQUIRE(game.update());
    CHECK(game.count(".card") == 0);
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(game.text_of("next") == "Next: 7 damage");
    CHECK(game.count(".machine.jumps") == 0);
    wait(game, 0.6F);
    CHECK(game.count(".machine.jumps") == 1);
    CHECK(game.text_of("player-health") == "48 / 50");
    CHECK(game.text_of("block") == "0");
    CHECK(game.text_of("next") == "Next: 7 damage");
    CHECK(game.count(".card") == 0);
    wait(game, 0.6F);
    CHECK(game.count(".machine.jumps") == 0);
    CHECK(game.count(".card") == 5);
    CHECK(game.count(".light.on") == 3);
    CHECK(game.text_of("next") == "Next: 5 damage");
    CHECK(game.text_of("next-grab") == "and it takes one of your cards");
    CHECK(game.text_of("cards-left") == "0");
    CHECK(game.problems.empty());
}

// The chosen card goes up, away from a mouse that is at its lower edge.
TEST_CASE("two clicks at one place play the card at each height of it") {
    for (const float height : {0.05F, 0.5F, 0.9F, 0.98F}) {
        TestGame game({.seed = 7, .start_with_fight = true});
        REQUIRE(game.game != nullptr);
        REQUIRE(game.update());
        const rkui_rect box = game.box_of("card-2");
        const TestGame::Point point{
            .x = box.x + (box.width / 2.0F),
            .y = box.y + (box.height * height),
        };
        game.click_at(point);
        wait(game, 0.5F);
        CHECK(game.count(".chosen #card-2") == 1);
        game.click_at(point);
        REQUIRE(game.update());
        CHECK(game.count(".card") == 4);
        CHECK(game.text_of("block") == "5");
    }
}

// The hand on the screen changes with the next frame. A press before it is on a
// card that is not there any more.
TEST_CASE("a press in the same frame as a played card chooses no other card") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("card-1");
    REQUIRE(game.update());
    const TestGame::Point other = game.middle_of("card-3");
    game.click("card-1");
    game.click_at(other);
    REQUIRE(game.update());
    CHECK(game.count(".card") == 4);
    CHECK(game.count(".chosen") == 0);
    game.click("card-3");
    REQUIRE(game.update());
    CHECK(game.count(".chosen #card-3") == 1);
}

TEST_CASE("presses while the enemy acts do nothing, now and later") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    const TestGame::Point end_turn = game.middle_of("end-turn");
    const TestGame::Point card = game.middle_of("card-2");
    game.click("end-turn");
    for (int frame = 0; frame < 54; ++frame) {
        REQUIRE(game.update());
        for (const TestGame::Point point : {end_turn, card}) {
            game.click_at(point);
        }
        rkui_accept(game.game->ui(), 1, nullptr);
        rkui_accept(game.game->ui(), 0, nullptr);
    }
    wait(game, enemy_time);
    CHECK(game.count(".card") == 5);
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count(".light.on") == 3);
    CHECK(game.text_of("player-health") == "43 / 50");
    CHECK(game.text_of("enemy-health") == "50 / 50");
}

TEST_CASE("a number shows each hit for a short time") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_twice(game, "card-0");
    CHECK(game.text_of("enemy-hit-0") == "-6");
    CHECK(!game.shows("enemy-hit-1"));
    // The second hit has its own number while the first one still shows.
    press_twice(game, "card-0");
    CHECK(game.shows("enemy-hit-0"));
    CHECK(game.text_of("enemy-hit-1") == "-6");
    wait(game, 1.5F);
    CHECK(!game.shows("enemy-hit-0"));
    CHECK(!game.shows("enemy-hit-1"));
    CHECK(!game.shows("player-hit-0"));
    game.click("end-turn");
    wait(game, 0.6F);
    CHECK(game.text_of("player-hit-0") == "-7");
    wait(game, 1.5F);
    CHECK(!game.shows("player-hit-0"));
}

TEST_CASE("End turn also puts the chosen card down") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("card-1");
    REQUIRE(game.update());
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.count(".card") == 5);
    CHECK(game.count(".chosen") == 0);
}

TEST_CASE("the first frame already shows where the focus is") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.style_of("card-0", "box-shadow") != game.style_of("card-1", "box-shadow"));
}

TEST_CASE("the number of a hit also shows after a very long frame") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("end-turn");
    REQUIRE(game.game->update(1280.0F, 720.0F, 3.0F));
    CHECK(game.text_of("player-health") == "43 / 50");
    CHECK(game.text_of("player-hit-0") == "-7");
}

TEST_CASE("the bars get shorter with the health") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    const float full = game.box_of("enemy-bar").width;
    CHECK(std::abs(game.box_of("player-bar").width - (full * 9.0F / 14.0F)) < 2.0F);
    const float full_player = game.box_of("player-bar").width;
    press_twice(game, "card-0");
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(std::abs(game.box_of("enemy-bar").width - (full * 44.0F / 50.0F)) < 1.0F);
    CHECK(std::abs(game.box_of("player-bar").width - (full_player * 43.0F / 50.0F)) < 1.0F);
}

TEST_CASE("a hit that the block stopped shows that it was blocked") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_twice(game, "card-2");
    press_twice(game, "card-2");
    CHECK(game.text_of("block") == "10");
    CHECK(!game.shows("enemy-hit-0"));
    game.click("end-turn");
    wait(game, 0.6F);
    CHECK(game.text_of("player-blocked-0") == "Blocked");
    CHECK(!game.shows("player-hit-0"));
    CHECK(game.text_of("player-health") == "50 / 50");
}

namespace {

void go(const TestGame& game, rkui_nav_direction direction) {
    CHECK(rkui_navigate(game.game->ui(), direction, nullptr) == RKUI_OK);
    REQUIRE(game.update());
}

// Enter, Space or A goes down and up.
void accept(const TestGame& game) {
    CHECK(rkui_accept(game.game->ui(), 1, nullptr) == RKUI_OK);
    REQUIRE(game.update());
    CHECK(rkui_accept(game.game->ui(), 0, nullptr) == RKUI_OK);
    REQUIRE(game.update());
}

} // namespace

TEST_CASE(
    "a player with no mouse goes left and right between the cards, and up and down to End turn") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.focus() == "card-0");
    for (const std::string_view id : {"card-1", "card-2", "card-3", "card-4", "end-turn"}) {
        go(game, RKUI_NAV_RIGHT);
        CHECK(game.focus() == id);
    }
    go(game, RKUI_NAV_LEFT);
    CHECK(game.focus() == "card-4");
    go(game, RKUI_NAV_LEFT);
    CHECK(game.focus() == "card-3");
    go(game, RKUI_NAV_DOWN);
    CHECK(game.focus() == "end-turn");
    go(game, RKUI_NAV_UP);
    CHECK(game.focus().starts_with("card-"));
}

TEST_CASE("the focus goes to the nearest card that can be played, or to End turn") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    for (int steps = 0; steps < 4; ++steps) {
        go(game, RKUI_NAV_RIGHT);
    }
    accept(game);
    accept(game);
    CHECK(game.count(".card") == 4);
    CHECK(game.focus() == "card-3");
    go(game, RKUI_NAV_LEFT);
    go(game, RKUI_NAV_LEFT);
    accept(game);
    accept(game);
    CHECK(game.count(".card") == 3);
    CHECK(game.focus() == "card-1");
    accept(game);
    accept(game);
    // No energy is left.
    CHECK(game.count(".card") == 2);
    CHECK(game.focus() == "end-turn");
    accept(game);
    CHECK(game.count(".card") == 0);
    CHECK(game.focus().empty());
    wait(game, enemy_time);
    CHECK(game.count(".card") == 5);
    CHECK(game.focus() == "card-0");
}

// Metronome costs no energy, so it is the only card that stays in reach.
TEST_CASE("with no energy left, the focus finds Metronome") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("end-turn");
    wait(game, enemy_time);
    REQUIRE(game.count("#card-2.metronome") == 1);
    // Coin shield and Metronome stay.
    for (const std::string_view card : {"card-4", "card-3", "card-0"}) {
        press_twice(game, card);
    }
    CHECK(game.count(".light.on") == 0);
    CHECK(game.count(".metronome") == 1);
    const std::string metronome = game.focus();
    CHECK(game.count("#" + metronome + ".metronome") == 1);
    // Up finds it too, and it is not the first card of the hand.
    CHECK(metronome != "card-0");
    go(game, RKUI_NAV_DOWN);
    CHECK(game.focus() == "end-turn");
    go(game, RKUI_NAV_UP);
    CHECK(game.focus() == metronome);
    accept(game);
    accept(game);
    CHECK(game.count(".metronome") == 0);
    CHECK(game.focus() == "end-turn");
}

TEST_CASE("Enter opens the story and then the fight, and presses nothing in it") {
    TestGame game({.seed = 7});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    accept(game);
    REQUIRE(game.update());
    CHECK(game.shows("line-1"));
    accept(game);
    REQUIRE(game.update());
    CHECK(game.focus() == "card-0");
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count(".card") == 5);
}

TEST_CASE("back puts the chosen card down, and the focus stays") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    go(game, RKUI_NAV_RIGHT);
    accept(game);
    CHECK(game.count(".chosen") == 1);
    CHECK(rkui_back(game.game->ui(), nullptr) == RKUI_OK);
    REQUIRE(game.update());
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count(".card") == 5);
    CHECK(game.focus() == "card-1");
    CHECK(game.problems.empty());
}

namespace {

// Ends two turns of a new fight, up to the step in which the claw takes a card.
void go_to_the_grab(const TestGame& game) {
    REQUIRE(game.update());
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.count(".taken") == 0);
    game.click("end-turn");
    wait(game, 1.1F);
}

} // namespace

TEST_CASE("the player sees which card the claw takes, and cannot play in that time") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    go_to_the_grab(game);
    // The new hand has 5 cards, and one of them is on its way to the claw.
    CHECK(game.count(".card") == 5);
    REQUIRE(game.count(".taken .card") == 1);
    CHECK(!game.shows("held"));
    CHECK(game.count(".machine .claw.down") == 1);
    press_twice(game, "card-0");
    CHECK(game.count(".card") == 5);
    CHECK(game.count(".chosen") == 0);
    wait(game, enemy_time);
    CHECK(game.count(".card") == 4);
    CHECK(game.count(".taken") == 0);
    CHECK(game.count(".claw.down") == 0);
    CHECK(game.problems.empty());
}

TEST_CASE("the claw holds the card for one turn and gives it back") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    go_to_the_grab(game);
    const std::string card = game.text_of(game.first(".taken .card"));
    wait(game, enemy_time);
    const std::string held = game.text_of("held");
    constexpr std::string_view before = "In the claw: ";
    REQUIRE(held.starts_with(before));
    CHECK(card.contains(held.substr(before.size())));
    CHECK(game.count(".claw .small-card") == 1);
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.count(".card") == 6);
    // All 6 cards have a place between the player and End turn.
    const rkui_rect last = game.box_of("card-5");
    CHECK(last.x + last.width < game.box_of("end-turn").x);
    CHECK(last.x > game.box_of("card-4").x + game.box_of("card-4").width);
    CHECK(game.text_of("card-5") == card);
    CHECK(!game.shows("held"));
    CHECK(game.problems.empty());
}

namespace {

// Plays the fight of seed 7 up to its last card, as the test of the rules does:
// all attacks of each turn. The claw machine then has 2 health.
void play_to_the_last_card(const TestGame& game) {
    for (int turns = 0; turns < 9; ++turns) {
        for (std::string card = game.first(".quick_jab:not(:disabled)"); !card.empty();
             card = game.first(".quick_jab:not(:disabled)")) {
            game.click(card);
            REQUIRE(game.update());
            if (game.text_of("enemy-health") == "2 / 50") {
                return;
            }
            game.click(card);
            REQUIRE(game.update());
        }
        game.click("end-turn");
        wait(game, enemy_time);
    }
}

void win(const TestGame& game) {
    play_to_the_last_card(game);
    REQUIRE(game.count(".chosen") == 1);
    // The numbers of the hits before this one go away.
    wait(game, 1.0F);
    CHECK(game.count(".number p") == 0);
    accept(game);
}

} // namespace

TEST_CASE("the player wins: the last hit shows first, and then the choices") {
    TestGame game({.seed = 7, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    win(game);
    CHECK(game.text_of("enemy-health") == "0 / 50");
    CHECK(game.count(".numbers.at-enemy p") == 1);
    CHECK(!game.shows("won"));
    CHECK(game.focus().empty());
    // A player who presses fast must not start a new fight.
    accept(game);
    game.click("end-turn");
    wait(game, 2.0F);
    CHECK(game.text_of("won") == "You win");
    CHECK(!game.shows("lost"));
    CHECK(game.focus() == "play-again");
    CHECK(game.text_of("enemy-health") == "0 / 50");
    CHECK(game.problems.empty());
}

TEST_CASE("the player loses when the health is gone") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    for (int turns = 0; turns < 7; ++turns) {
        game.click("end-turn");
        wait(game, enemy_time);
    }
    game.click("end-turn");
    wait(game, 1.2F);
    // The last hit shows before the choices.
    CHECK(game.text_of("player-health") == "0 / 50");
    CHECK(!game.shows("lost"));
    wait(game, enemy_time);
    CHECK(game.text_of("player-health") == "0 / 50");
    CHECK(game.text_of("lost") == "You lose");
    CHECK(!game.shows("won"));
    CHECK(game.count(".card") == 0);
    CHECK(game.focus() == "go-on");
    CHECK(game.problems.empty());
}

TEST_CASE("Play again starts a new fight with other cards") {
    TestGame game({.seed = 7, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    win(game);
    wait(game, 2.0F);
    accept(game);
    CHECK(game.text_of("enemy-health") == "50 / 50");
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(game.count(".card") == 5);
    CHECK(!game.shows("won"));
    CHECK(game.focus() == "card-0");
    // The new fight has seed 8.
    TestGame next({.seed = 8, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(next.game != nullptr);
    REQUIRE(next.update());
    for (const std::string_view card : {"card-0", "card-1", "card-2", "card-3", "card-4"}) {
        CHECK(game.text_of(card) == next.text_of(card));
    }
    CHECK(game.problems.empty());
}

TEST_CASE("a double click on Back to the title does not start a new fight") {
    TestGame game({.seed = 7, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    win(game);
    wait(game, 2.0F);
    const TestGame::Point point = game.middle_of("to-title");
    for (int clicks = 0; clicks < 2; ++clicks) {
        game.click_at(point);
        wait(game, 0.1F);
    }
    CHECK(game.shows("play"));
}

TEST_CASE("the choices at the end hide no other text") {
    TestGame game({.seed = 7, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    win(game);
    wait(game, 2.0F);
    const rkui_rect result = game.box_of("result");
    CHECK(result.x + result.width < game.box_of("enemy-health").x);
    CHECK(result.y + result.height < game.box_of("card-0").y);
}

TEST_CASE("Back to the title shows the title screen, and Play works again") {
    TestGame game({.seed = 7, .start_with_fight = true, .enemy = &claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    win(game);
    wait(game, 2.0F);
    go(game, RKUI_NAV_DOWN);
    CHECK(game.focus() == "to-title");
    accept(game);
    CHECK(game.shows("quit"));
    CHECK(game.focus() == "play");
    CHECK(!game.game->wants_quit());
    accept(game);
    CHECK(game.shows("end-turn"));
    CHECK(game.problems.empty());
}

TEST_CASE("with no music the ring rests, and each card misses the beat") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    CHECK(game.count(".beat.rests") == 1);
    CHECK(game.count(".mark") == 0);
    CHECK(!game.shows("verdict"));
    press_twice(game, "card-0");
    CHECK(game.text_of("verdict") == "Missed");
    CHECK(game.count(".lamp") == 4);
    CHECK(game.count(".lamp.on") == 0);
    CHECK(game.problems.empty());
}

TEST_CASE("Metronome tells its effect and its bonus, and the hand shows that the next card is "
          "sure") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("end-turn");
    wait(game, enemy_time);
    CHECK(game.text_of("card-2") == "0 Metronome Next card is on the beat On the beat Draw 1 card");
    CHECK(game.count(".hand.sure") == 0);
    press_twice(game, "card-2");
    CHECK(game.count(".hand.sure") == 1);
    CHECK(game.text_of("verdict") == "Missed");
    press_twice(game, "card-0");
    CHECK(game.count(".hand.sure") == 0);
    CHECK(game.text_of("verdict") == "On the beat!");
    CHECK(game.count(".lamp.on") == 1);
}
