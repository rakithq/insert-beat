// The way through a whole game on the real screens: the end of a fight, a new card, the
// prize counter, the cards of the player and the calm music.
#include "game/game.hpp"
#include "game/settings.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/way.hpp"
#include "test_game.hpp"
#include "way_player.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using insert_beat::game::BeatLevel;
using insert_beat::game::FirstScreen;
using insert_beat::game::Settings;
using insert_beat::test::check_texts_of_card;
using insert_beat::test::play_whole_game;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;
using insert_beat::test::TestGameOptions;
using insert_beat::test::WayPlayer;

namespace cards = insert_beat::rules::cards;

namespace {

constexpr Settings always_on_beat{.beat_level = BeatLevel::always};

WayPlayer make_player(const TestGame& game, std::uint64_t seed) {
    return WayPlayer(game, seed,
                     {
                         .press = [&game](std::string_view id) { game.click(id); },
                         .wait = [&game] { REQUIRE(game.update()); },
                     });
}

// A screen between two fights, after a fight with 28 health and 2 overdrives.
TestGameOptions at(FirstScreen screen, std::uint64_t seed = 7) {
    TestGameOptions options;
    options.seed = seed;
    options.first_screen = screen;
    return options;
}

void press(const TestGame& game, std::string_view id, int times = 1) {
    for (int count = 0; count < times; ++count) {
        game.click(id);
        REQUIRE(game.update());
    }
}

void go(const TestGame& game, rkui_nav_direction direction) {
    CHECK(rkui_navigate(game.game->ui(), direction, nullptr) == RKUI_OK);
    REQUIRE(game.update());
}

void go_back(const TestGame& game) {
    CHECK(rkui_back(game.game->ui(), nullptr) == RKUI_OK);
    REQUIRE(game.update());
}

void accept(const TestGame& game) {
    CHECK(rkui_accept(game.game->ui(), 1, nullptr) == RKUI_OK);
    CHECK(rkui_accept(game.game->ui(), 0, nullptr) == RKUI_OK);
    REQUIRE(game.update());
}

bool is_inside(const rkui_rect& box, const TestGame::Point& point) {
    return point.x >= box.x && point.x <= box.x + box.width && point.y >= box.y &&
           point.y <= box.y + box.height;
}

} // namespace

// A whole game.

TEST_CASE("the player goes through all three fights, and each screen shows what the rules say") {
    for (const std::uint64_t seed : {7U, 21U}) {
        const TestGame game({.seed = seed, .settings = always_on_beat});
        REQUIRE(game.update());
        game.click("play");
        REQUIRE(game.update());
        WayPlayer player = make_player(game, seed);
        play_whole_game(game, player);
        CHECK(game.text_of("all-won") == "You beat all three machines.");
        CHECK(!game.shows("go-on"));
        CHECK(!game.shows("got-tokens"));
        // Play again is a new game with the next seed.
        press(game, "play-again");
        CHECK(game.text_of("enemy-name") == "Claw machine");
        CHECK(game.text_of("player-health") == "50 / 50");
        WayPlayer next = make_player(game, seed + 1);
        next.play_fight();
        CHECK(game.shows("go-on"));
    }
}

TEST_CASE("the end of a won fight tells what the player got") {
    const TestGame game({.seed = 7, .start_with_fight = true, .settings = always_on_beat});
    REQUIRE(game.update());
    CHECK(game.count(".next") == 1);
    WayPlayer player = make_player(game, 7);
    player.play_fight();
    CHECK(game.text_of("got-health") == std::format("+{} health", player.reward().health));
    CHECK(game.text_of("got-tokens") == "+15 tokens");
    REQUIRE(player.reward().overdrive_tokens > 0);
    CHECK(game.shows("got-overdrive-tokens"));
    CHECK(!game.shows("play-again"));
    CHECK(!game.shows("to-title"));
    const rkui_rect result = game.box_of("result");
    CHECK(result.x + result.width < game.box_of("enemy-health").x);
    CHECK(result.y + result.height < game.box_of("ring").y);
}

TEST_CASE("the buttons after the last fight are not where the title screen has Play") {
    const TestGame game({.seed = 7, .settings = always_on_beat});
    REQUIRE(game.update());
    const rkui_rect play = game.box_of("play");
    game.click("play");
    REQUIRE(game.update());
    WayPlayer player = make_player(game, 7);
    play_whole_game(game, player);
    CHECK(!is_inside(play, game.middle_of("to-title")));
    const rkui_rect result = game.box_of("result");
    CHECK(result.y + result.height < game.box_of("ring").y);
    press(game, "to-title");
    CHECK(game.focus() == "play");
}

TEST_CASE("a lost fight ends the game, and Play again starts with the claw machine") {
    const TestGame game({.seed = 7, .start_with_fight = true, .settings = always_on_beat});
    REQUIRE(game.update());
    WayPlayer player = make_player(game, 7);
    player.play_fight();
    press(game, "go-on");
    press(game, "skip");
    press(game, "go-on");
    CHECK(game.text_of("enemy-name") == "Dance machine");
    for (int frame = 0; frame < 6000 && !game.shows("lost"); ++frame) {
        if (!game.focus().empty()) {
            game.click("end-turn");
        }
        REQUIRE(game.update());
    }
    CHECK(game.focus() == "play-again");
    CHECK(!game.shows("go-on"));
    CHECK(!game.shows("all-won"));
    CHECK(!game.shows("got-tokens"));
    CHECK(game.text_of("player-health") == "0 / 50");
    CHECK(game.count(".next") == 0);
    CHECK(!game.shows("arrows-help"));
    accept(game);
    CHECK(game.text_of("enemy-name") == "Claw machine");
    CHECK(game.text_of("player-health") == "50 / 50");
    CHECK(game.problems.empty());
}

TEST_CASE("the cards of the options are the start pack of the way") {
    const TestGame game({
        .first_screen = FirstScreen::prize_counter,
        .cards = {"laser", "remix", "final_round", "remix", "side_step"},
    });
    REQUIRE(game.update());
    press(game, "go-on");
    CHECK(game.text_of("enemy-name") == "Dance machine");
    CHECK(game.count(".laser") == 1);
    CHECK(game.count(".remix") == 2);
    CHECK(game.count("#card-0.laser") == 1);
}

// A new card.

TEST_CASE("the first press chooses a new card, and the second one takes it") {
    const TestGame game(at(FirstScreen::choose_card));
    REQUIRE(game.update());
    CHECK(game.count(".card") == 3);
    CHECK(game.focus() == "card-0");
    CHECK(game.text_of("health") == "38 / 50");
    CHECK(game.text_of("tokens") == "17");
    CHECK(!game.shows("again"));
    press(game, "card-0");
    CHECK(game.count(".chosen #card-0") == 1);
    CHECK(game.shows("again"));
    CHECK(!game.shows("help"));
    press(game, "card-2");
    CHECK(game.count(".chosen") == 1);
    CHECK(game.count(".chosen #card-2") == 1);
    go_back(game);
    CHECK(game.count(".chosen") == 0);
    // After Back, the card needs two presses again.
    press(game, "card-2");
    CHECK(game.shows("skip"));
    const std::string name = game.text_of("name-2");
    press(game, "card-2");
    CHECK(!game.shows("skip"));
    CHECK(game.text_of("tokens") == "17");
    press(game, "your-cards");
    CHECK(game.text_of("count") == "11 cards");
    bool found = false;
    for (int place = 0; place < 11; ++place) {
        found = found || game.text_of(std::format("name-{}", place)) == name;
    }
    CHECK(found);
    CHECK(game.problems.empty());
}

TEST_CASE("Skip goes on with no new card") {
    const TestGame game(at(FirstScreen::choose_card));
    REQUIRE(game.update());
    press(game, "skip");
    CHECK(game.shows("take-out"));
    press(game, "your-cards");
    CHECK(game.text_of("count") == "10 cards");
}

TEST_CASE("all texts of each new card are in the card, on both screens") {
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 14; ++seed) {
        for (const FirstScreen screen : {FirstScreen::choose_card, FirstScreen::prize_counter}) {
            const TestGame game(at(screen, seed));
            REQUIRE(game.update());
            for (int place = 0; place < 3; ++place) {
                check_texts_of_card(game, place);
                seen.insert(game.text_of(std::format("name-{}", place)));
            }
        }
    }
    CHECK(seen.size() == 17);
}

// The prize counter.

TEST_CASE("each prize needs two presses, and the focus goes to the next one that the player can "
          "buy") {
    const TestGame game(at(FirstScreen::prize_counter));
    REQUIRE(game.update());
    CHECK(game.focus() == "card-0");
    CHECK(game.text_of("price-0") == "8 tokens");
    CHECK(game.text_of("health-price") == "6 tokens");
    CHECK(game.text_of("take-out-price") == "5 tokens");
    CHECK(game.count(".dark") == 0);
    press(game, "card-1");
    CHECK(game.text_of("tokens") == "17");
    CHECK(game.shows("again"));
    // Another prize puts the card down.
    press(game, "health");
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count("#health.picked") == 1);
    CHECK(game.text_of("tokens") == "17");
    press(game, "card-1", 2);
    CHECK(game.text_of("tokens") == "9");
    CHECK(game.focus() == "health");
    CHECK(game.text_of("reason-1") == "Bought");
    CHECK(game.text_of("reason-0") == "One card each visit");
    CHECK(game.text_of("reason-2") == "One card each visit");
    // The keyboard goes on from here.
    accept(game);
    accept(game);
    CHECK(game.text_of("health-now") == "50 / 50");
    CHECK(game.text_of("tokens") == "3");
    CHECK(game.text_of("health-reason") == "Bought");
    CHECK(game.text_of("take-out-reason") == "2 tokens short");
    CHECK(game.focus() == "go-on");
    CHECK(game.count(".dark") == 5);
    CHECK(game.problems.empty());
}

TEST_CASE("a dark prize gets the focus, and a press on it changes nothing") {
    const TestGame game(at(FirstScreen::prize_counter));
    REQUIRE(game.update());
    press(game, "card-0", 2);
    press(game, "health", 2);
    go(game, RKUI_NAV_UP);
    CHECK(game.focus() == "take-out");
    accept(game);
    CHECK(game.shows("take-out"));
    go(game, RKUI_NAV_UP);
    CHECK(game.focus() == "health");
    accept(game);
    accept(game);
    go(game, RKUI_NAV_LEFT);
    CHECK(game.focus() == "card-2");
    accept(game);
    accept(game);
    CHECK(game.text_of("tokens") == "3");
    CHECK(game.count(".chosen") == 0);
    CHECK(game.count(".picked") == 0);
    CHECK(!game.shows("again"));
}

TEST_CASE("the counter tells that the health is full and that the pack is too small") {
    // Without the beat, the player of the other tests wins seed 7 with 49 health.
    const TestGame game({
        .first_screen = FirstScreen::prize_counter,
        .cards = {"laser", "laser", "laser", "laser", "laser"},
    });
    REQUIRE(game.update());
    CHECK(game.text_of("take-out-reason") == "Your pack is too small");
    CHECK(!game.shows("health-reason"));
    press(game, "card-0", 2);
    CHECK(!game.shows("take-out-reason"));

    const TestGame full({.seed = 7, .start_with_fight = true, .settings = always_on_beat});
    REQUIRE(full.update());
    WayPlayer player = make_player(full, 7);
    player.play_fight();
    REQUIRE(player.state().health == 50);
    press(full, "go-on");
    press(full, "skip");
    CHECK(full.text_of("health-reason") == "Your health is full");
    press(full, "health", 2);
    CHECK(full.text_of("tokens") == std::to_string(player.state().tokens));
}

TEST_CASE("the player can leave the counter at once, also with fast presses") {
    const TestGame game(at(FirstScreen::prize_counter));
    REQUIRE(game.update());
    // Two clicks between two frames.
    game.click("go-on");
    game.click("go-on");
    REQUIRE(game.update());
    CHECK(game.text_of("enemy-name") == "Dance machine");
    CHECK(game.text_of("player-health") == "38 / 50");
    CHECK(game.problems.empty());
}

namespace {

// `leave` is the button that leaves the screen. It comes second and does nothing.
void check_that_your_cards_comes_before(FirstScreen screen, std::string_view leave) {
    const TestGame game(at(screen));
    REQUIRE(game.update());
    game.click("your-cards");
    game.click(leave);
    REQUIRE(game.update());
    REQUIRE(game.shows("pack"));
    press(game, "back");
    CHECK(game.shows(leave));
}

} // namespace

TEST_CASE("the first of two buttons in the same frame counts") {
    const TestGame game(at(FirstScreen::prize_counter));
    REQUIRE(game.update());
    game.click("go-on");
    game.click("take-out");
    game.click("your-cards");
    REQUIRE(game.update());
    CHECK(game.text_of("enemy-name") == "Dance machine");

    check_that_your_cards_comes_before(FirstScreen::choose_card, "skip");
    check_that_your_cards_comes_before(FirstScreen::prize_counter, "go-on");
}

TEST_CASE("many presses between two frames buy and take only one thing") {
    const TestGame game(at(FirstScreen::choose_card));
    REQUIRE(game.update());
    for (int presses = 0; presses < 5; ++presses) {
        game.click("card-1");
    }
    game.click("skip");
    REQUIRE(game.update());
    REQUIRE(game.shows("take-out"));
    for (int presses = 0; presses < 5; ++presses) {
        game.click("card-1");
    }
    REQUIRE(game.update());
    CHECK(game.text_of("tokens") == "9");
    press(game, "take-out");
    for (int presses = 0; presses < 5; ++presses) {
        game.click("card-0");
    }
    game.click("back");
    REQUIRE(game.update());
    CHECK(game.text_of("tokens") == "4");
    press(game, "your-cards");
    CHECK(game.text_of("count") == "11 cards");
    CHECK(game.problems.empty());
}

TEST_CASE("a double click on a button does nothing on the next screen that costs or leaves") {
    const TestGame title({.seed = 7, .settings = always_on_beat});
    REQUIRE(title.update());
    title.click("play");
    REQUIRE(title.update());
    WayPlayer player = make_player(title, 7);
    player.play_fight();
    const TestGame::Point go_on = title.middle_of("go-on");
    press(title, "go-on");
    for (const std::string_view id : {"skip", "your-cards"}) {
        CHECK(!is_inside(title.box_of(id), go_on));
    }
    const TestGame::Point skip = title.middle_of("skip");
    const TestGame::Point look = title.middle_of("your-cards");
    press(title, "your-cards");
    CHECK(!is_inside(title.box_of("back"), look));
    const TestGame::Point back = title.middle_of("back");
    press(title, "back");
    CHECK(!is_inside(title.box_of("skip"), back));
    press(title, "skip");
    for (const std::string_view id : {"go-on", "take-out", "your-cards"}) {
        CHECK(!is_inside(title.box_of(id), skip));
        CHECK(!is_inside(title.box_of(id), back));
    }
    const TestGame::Point leave = title.middle_of("go-on");
    const TestGame::Point take_out = title.middle_of("take-out");
    press(title, "take-out");
    CHECK(!is_inside(title.box_of("back"), take_out));
    press(title, "back");
    press(title, "go-on");
    CHECK(!is_inside(title.box_of("end-turn"), leave));
}

// The cards of the player.

TEST_CASE("Your cards shows the whole pack with equal cards together") {
    TestGameOptions options = at(FirstScreen::your_cards);
    options.cards = {"metronome", "quick_jab", "coin_shield", "quick_jab"};
    const TestGame game(options);
    REQUIRE(game.update());
    CHECK(game.text_of("look") == "YOUR CARDS");
    CHECK(game.text_of("count") == "4 cards");
    CHECK(game.count(".card") == 4);
    CHECK(game.focus() == "card-0");
    for (const std::string_view card :
         {"#card-0.quick_jab", "#card-1.quick_jab", "#card-2.coin_shield", "#card-3.metronome"}) {
        CHECK(game.count(card) == 1);
    }
}

TEST_CASE("Your cards changes nothing, and Back returns to the same button") {
    for (const FirstScreen screen : {FirstScreen::choose_card, FirstScreen::prize_counter}) {
        const TestGame game(at(screen));
        REQUIRE(game.update());
        press(game, "your-cards");
        CHECK(game.text_of("count") == "10 cards");
        press(game, "card-3", 3);
        CHECK(game.count(".chosen") == 0);
        press(game, "back");
        CHECK(game.focus() == "your-cards");
        press(game, "your-cards");
        go_back(game);
        CHECK(game.focus() == "your-cards");
        CHECK(game.text_of("tokens") == "17");
        CHECK(game.problems.empty());
    }
}

namespace {

// All 20 cards. The last row has two of them.
TestGameOptions with_all_cards() {
    std::vector<std::string_view> names;
    names.reserve(cards::all.size());
    for (const auto& card : cards::all) {
        names.emplace_back(card.id);
    }
    // The screen sorts them.
    std::ranges::reverse(names);
    TestGameOptions options = at(FirstScreen::your_cards);
    options.cards = std::move(names);
    return options;
}

// The card at this place has the focus, and the player sees all of it.
void check_card_with_focus(const TestGame& game, int place) {
    CHECK(game.focus() == std::format("card-{}", place));
    CHECK(game.count(std::format("#card-{}.{}", place,
                                 cards::all.at(static_cast<std::size_t>(place)).id)) == 1);
    check_texts_of_card(game, place);
    const rkui_rect card = game.box_of(game.focus());
    const rkui_rect pack = game.box_of("pack");
    CHECK(card.y >= pack.y);
    CHECK(card.y + card.height <= pack.y + pack.height);
}

} // namespace

TEST_CASE("the card with the focus is always fully in view, and each card can get it") {
    const TestGame game(with_all_cards());
    REQUIRE(game.update());
    CHECK(game.count(".card") == 20);
    // Each row from the left to the right, and then down and back to the left.
    for (int place = 0; place < 19; ++place) {
        check_card_with_focus(game, place);
        if (place % 6 < 5) {
            go(game, RKUI_NAV_RIGHT);
            continue;
        }
        go(game, RKUI_NAV_DOWN);
        // The last row is shorter, so its last card comes.
        check_card_with_focus(game, std::min(place + 6, 19));
        for (int step = std::min(place + 6, 19); step > place + 1; --step) {
            go(game, RKUI_NAV_LEFT);
        }
    }
    check_card_with_focus(game, 19);
    for (const int above : {13, 7, 1}) {
        go(game, RKUI_NAV_UP);
        check_card_with_focus(game, above);
    }
    go(game, RKUI_NAV_UP);
    CHECK(game.focus() == "back");
    go(game, RKUI_NAV_DOWN);
    CHECK(game.focus() == "card-0");
    CHECK(game.problems.empty());
}

TEST_CASE("a press on a card that is only partly visible scrolls to it") {
    const TestGame game(with_all_cards());
    REQUIRE(game.update());
    const rkui_rect card = game.box_of("card-13");
    const rkui_rect pack = game.box_of("pack");
    REQUIRE(card.y < pack.y + pack.height);
    REQUIRE(card.y + card.height > pack.y + pack.height);
    game.click_at({.x = card.x + (card.width / 2.0F), .y = card.y + 10.0F});
    REQUIRE(game.update());
    check_card_with_focus(game, 13);
}

TEST_CASE("the first press chooses the card to take out, and Back pays nothing") {
    const TestGame game(at(FirstScreen::prize_counter));
    REQUIRE(game.update());
    press(game, "take-out");
    CHECK(game.text_of("take") == "TAKE A CARD OUT");
    CHECK(game.text_of("help") == "Choose a card to take out of your pack for 5 tokens.");
    CHECK(game.text_of("tokens") == "17");
    press(game, "card-9");
    CHECK(game.count(".chosen #card-9") == 1);
    CHECK(game.text_of("again") == "Press it again to take it out for 5 tokens.");
    // Escape first puts the card down, and then goes back.
    go_back(game);
    CHECK(game.count(".chosen") == 0);
    CHECK(game.shows("take"));
    go_back(game);
    CHECK(game.focus() == "take-out");
    CHECK(game.text_of("tokens") == "17");
    press(game, "take-out");
    press(game, "card-9");
    press(game, "back");
    CHECK(game.text_of("tokens") == "17");
    press(game, "take-out");
    CHECK(game.count(".metronome") == 1);
    press(game, "card-9", 2);
    CHECK(game.text_of("tokens") == "12");
    CHECK(game.text_of("take-out-reason") == "Bought");
    CHECK(game.focus() == "card-0");
    press(game, "take-out");
    CHECK(game.shows("go-on"));
    press(game, "your-cards");
    CHECK(game.text_of("count") == "9 cards");
    CHECK(game.count(".metronome") == 0);
    CHECK(game.problems.empty());
}

// The calm music.

namespace {

// Three of them on the beat win the first fight.
constexpr std::string_view strong_card = "final_round";

// The number of layers that sound in the next beat. A layer can have a short rest.
std::size_t layers_in_a_beat(PlayedGame& play) {
    std::size_t most = 0;
    for (const double end = play.now() + PlayedGame::seconds_in_a_beat; play.now() < end;) {
        play.run_frame();
        most = std::max(most, play.layers().size());
    }
    return most;
}

// Plays this card until the fight is over, and waits for the choices.
void win_with_strong_cards(PlayedGame& play) {
    for (int turns = 0; turns < 20 && !play.game.shows("result"); ++turns) {
        if (play.game.count(".card") > 0) {
            play.press_at(play.now() + PlayedGame::frame_seconds, "card-0");
            play.press_at(play.now() + PlayedGame::frame_seconds, "card-0");
            play.skip(0.5);
        }
        if (play.game.text_of("enemy-health").starts_with("0 ")) {
            play.skip(1.6);
        } else {
            play.press_at(play.now() + PlayedGame::frame_seconds, "end-turn");
            play.skip(4.0);
        }
    }
    REQUIRE(play.game.shows("won"));
}

} // namespace

TEST_CASE("the calm music follows the end of a won fight, plays on through all screens, and the "
          "fill comes after it") {
    PlayedGame play({
        .settings = always_on_beat,
        .cards = {strong_card, strong_card, strong_card, strong_card, strong_card, strong_card},
    });
    play.skip(1.0);
    win_with_strong_cards(play);
    play.skip(1.0);
    CHECK(play.section() == "end_to_calm");
    play.press_at(play.now(), "go-on");
    CHECK(play.section() == "end_to_calm");
    // The end has 4 bars of 2 seconds.
    play.skip(9.0);
    REQUIRE(play.section() == "calm");
    // The last notes of the end sound for 5 seconds more.
    play.skip(5.0);
    CHECK(layers_in_a_beat(play) == 3);
    for (const std::string_view button : {"skip", "your-cards", "back"}) {
        play.press_at(play.now(), button);
        CHECK(play.section() == "calm");
    }
    // The part has 8 bars, and it repeats with no break.
    play.listen_from_now();
    const std::size_t start = play.sound().size();
    play.skip(17.0);
    CHECK(play.section() == "calm");
    std::size_t silent = 0;
    std::size_t longest_silence = 0;
    for (std::size_t sample = start; sample < play.sound().size(); ++sample) {
        silent = std::abs(play.sound().at(sample)) < 0.0005F ? silent + 1 : 0;
        longest_silence = std::max(longest_silence, silent);
    }
    // Two samples for each time, so this is less than 0.1 seconds.
    CHECK(longest_silence < 9600);
    play.press_at(play.now(), "go-on");
    play.run(0.6);
    CHECK(play.section() == "fill");
    play.skip(2.2);
    CHECK(play.section() == "battle");
    CHECK(play.game.text_of("enemy-name") == "Dance machine");
    CHECK(play.game.problems.empty());
}

TEST_CASE("the next fight can also start while the music of the end plays") {
    PlayedGame play({
        .settings = always_on_beat,
        .cards = {strong_card, strong_card, strong_card, strong_card, strong_card, strong_card},
    });
    play.skip(1.0);
    win_with_strong_cards(play);
    for (const std::string_view button : {"go-on", "skip", "go-on"}) {
        play.press_at(play.now(), button);
    }
    play.run(0.6);
    CHECK(play.section() == "fill");
    play.skip(2.2);
    CHECK(play.section() == "battle");
}

TEST_CASE("after a lost fight and after the last one no calm music comes") {
    PlayedGame lost;
    lost.skip(1.0);
    while (!lost.game.shows("result")) {
        lost.press_at(lost.now() + PlayedGame::frame_seconds, "end-turn");
        lost.skip(4.0);
    }
    CHECK(lost.section() == "end");
    lost.skip(9.0);
    CHECK(lost.section().empty());

    constexpr std::array<std::string_view, 3> names{
        "Claw machine",
        "Dance machine",
        "The oldest machine",
    };
    PlayedGame won({
        .settings = always_on_beat,
        .cards = {strong_card, strong_card, strong_card, strong_card, strong_card, strong_card},
    });
    won.skip(1.0);
    for (const std::string_view name : names) {
        CHECK(won.game.text_of("enemy-name") == name);
        win_with_strong_cards(won);
        for (const std::string_view button : {"go-on", "skip", "go-on"}) {
            if (won.game.shows(button)) {
                won.press_at(won.now(), button);
            }
        }
        won.skip(1.0);
    }
    CHECK(won.section() == "end");
    won.skip(9.0);
    CHECK(won.section().empty());
    CHECK(won.game.shows("all-won"));
}

TEST_CASE("a program that starts between two fights has the calm music at once") {
    for (const FirstScreen screen :
         {FirstScreen::choose_card, FirstScreen::prize_counter, FirstScreen::your_cards}) {
        PlayedGame play({.first_screen = screen});
        play.skip(0.5);
        CHECK(play.section() == "calm");
        CHECK(layers_in_a_beat(play) == 3);
        CHECK(play.game.problems.empty());
    }
}

TEST_CASE("a bought card and a taken card make a sound") {
    PlayedGame play({.first_screen = FirstScreen::choose_card});
    play.skip(0.5);
    play.press_at(play.now(), "card-0");
    CHECK(play.game.playing("power") == 0);
    play.press_at(play.now() + 0.1, "card-0");
    CHECK(play.game.playing("power") == 1);
}
