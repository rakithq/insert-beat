#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::rules::Card;
using insert_beat::rules::EnemyTurn;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackRow;
using insert_beat::rules::PlayedCard;
namespace cards = insert_beat::rules::cards;

namespace {

constexpr bool on_beat = true;
constexpr bool off_beat = false;

} // namespace

TEST_CASE("a fight starts with full health, 5 cards and 3 energy, and shows the first action") {
    const Fight fight(1);
    const FightState& state = fight.state();
    CHECK(state.player_health == 50);
    CHECK(state.enemy_health == 50);
    CHECK(state.block == 0);
    CHECK(state.energy == 3);
    CHECK(state.hand.size() == 5);
    CHECK(state.cards_left == 5);
    CHECK(state.next_action.damage == 7);
    CHECK(!state.next_action.grab);
    CHECK(!state.held_card);
    CHECK(state.lamps == 0);
    CHECK(!state.next_on_beat);
    CHECK(state.outcome == Outcome::open);
}

namespace {

int count(std::span<const Card> cards, std::string_view id) {
    return static_cast<int>(
        std::ranges::count_if(cards, [id](const Card& card) { return card.id == id; }));
}

// The place of a card with this name in the hand, or the size of the hand when
// it has none.
std::size_t place(const Fight& fight, std::string_view id) {
    const std::vector<Card>& hand = fight.state().hand;
    return static_cast<std::size_t>(
        std::ranges::find_if(hand, [id](const Card& card) { return card.id == id; }) -
        hand.begin());
}

} // namespace

TEST_CASE("Quick jab costs 1 energy, does 6 damage and leaves the hand") {
    Fight fight(1);
    const int jabs = count(fight.state().hand, "quick_jab");
    REQUIRE(jabs > 0);
    CHECK(fight.play(place(fight, "quick_jab"), off_beat));
    CHECK(fight.state().enemy_health == 44);
    CHECK(fight.state().energy == 2);
    CHECK(fight.state().block == 0);
    CHECK(fight.state().hand.size() == 4);
    CHECK(count(fight.state().hand, "quick_jab") == jabs - 1);
}

TEST_CASE("Coin shield costs 1 energy and gives block 5, and two of them give 10") {
    Fight fight(1);
    REQUIRE(count(fight.state().hand, "coin_shield") >= 2);
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    CHECK(fight.state().block == 5);
    CHECK(fight.state().energy == 2);
    CHECK(fight.state().enemy_health == 50);
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    CHECK(fight.state().block == 10);
}

TEST_CASE("a place with no card is refused and changes nothing") {
    Fight fight(1);
    CHECK(!fight.play(5, off_beat));
    CHECK(!fight.play(static_cast<std::size_t>(-1), off_beat));
    CHECK(fight.state().hand.size() == 5);
    CHECK(fight.state().energy == 3);
}

TEST_CASE("with no energy left, only Metronome can be played") {
    Fight fight(1);
    REQUIRE(count(fight.state().hand, "metronome") == 1);
    while (fight.state().energy > 0) {
        REQUIRE(fight.play(place(fight, "metronome") == 0 ? 1 : 0, off_beat));
    }
    const int health = fight.state().enemy_health;
    const int block = fight.state().block;
    const std::size_t metronome = place(fight, "metronome");
    CHECK(!fight.play(metronome == 0 ? 1 : 0, off_beat));
    CHECK(fight.state().hand.size() == 2);
    CHECK(fight.play(metronome, off_beat));
    CHECK(fight.state().hand.size() == 1);
    CHECK(fight.state().energy == 0);
    CHECK(fight.state().enemy_health == health);
    CHECK(fight.state().block == block);
}

TEST_CASE("the claw machine does 7, 5 and 9 damage again and again, and shows it before") {
    Fight fight(1);
    int health = 50;
    for (const int damage : {7, 5, 9, 7, 5, 9}) {
        CHECK(fight.state().next_action.damage == damage);
        CHECK(fight.state().next_action.grab == (damage == 5));
        const auto turn = fight.end_turn();
        REQUIRE(turn.has_value());
        CHECK(turn->damage == damage);
        health -= damage;
        CHECK(fight.state().player_health == health);
    }
}

TEST_CASE("block stops damage in the next action, and then it is gone") {
    Fight fight(1);
    REQUIRE(count(fight.state().hand, "coin_shield") >= 2);
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    // 7 damage against a block of 10: the 3 that are left do not stay.
    const auto turn = fight.end_turn();
    REQUIRE(turn.has_value());
    CHECK(turn->damage == 0);
    CHECK(fight.state().player_health == 50);
    CHECK(fight.state().block == 0);
}

TEST_CASE("block that is too small stops a part of the damage") {
    Fight fight(1);
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    const auto turn = fight.end_turn();
    REQUIRE(turn.has_value());
    CHECK(turn->damage == 2);
    CHECK(fight.state().player_health == 48);
}

TEST_CASE("the next turn has 5 other cards and 3 energy again") {
    Fight fight(1);
    CHECK(fight.play(0, off_beat));
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().energy == 3);
    CHECK(fight.state().hand.size() == 5);
    CHECK(fight.state().cards_left == 0);
}

namespace {

// Plays each card with this name that the hand has and the energy allows.
void play_all(Fight& fight, std::string_view id) {
    while (fight.play(place(fight, id), off_beat)) {
    }
}

} // namespace

TEST_CASE("the player wins when the claw machine has no health, and then nothing moves") {
    Fight fight(1);
    for (int turns = 0; turns < 6 && fight.state().outcome == Outcome::open; ++turns) {
        play_all(fight, "quick_jab");
        play_all(fight, "coin_shield");
        if (fight.state().outcome == Outcome::open) {
            REQUIRE(fight.end_turn().has_value());
        }
    }
    CHECK(fight.state().outcome == Outcome::won);
    CHECK(fight.state().enemy_health == 0);
    CHECK(fight.state().player_health > 0);
    const int health = fight.state().player_health;
    const std::size_t cards = fight.state().hand.size();
    REQUIRE(cards > 0);
    CHECK(!fight.play(0, off_beat));
    CHECK(!fight.end_turn().has_value());
    CHECK(fight.state().player_health == health);
    CHECK(fight.state().hand.size() == cards);
}

TEST_CASE("the player loses when the player has no health, and then nothing moves") {
    Fight fight(1);
    // 7 + 5 + 9 + 7 + 5 + 9 + 7 = 49.
    for (int turns = 0; turns < 7; ++turns) {
        REQUIRE(fight.end_turn().has_value());
        CHECK(fight.state().outcome == Outcome::open);
    }
    CHECK(fight.state().player_health == 1);
    const auto turn = fight.end_turn();
    REQUIRE(turn.has_value());
    CHECK(turn->damage == 1);
    CHECK(!turn->taken);
    CHECK(fight.state().player_health == 0);
    CHECK(fight.state().outcome == Outcome::lost);
    CHECK(fight.state().hand.empty());
    CHECK(!fight.play(0, off_beat));
    CHECK(!fight.end_turn().has_value());
    CHECK(fight.state().player_health == 0);
}

namespace {

// Ends the turn that comes before the grab, and then the turn of the grab.
EnemyTurn end_the_turn_of_the_grab(Fight& fight) {
    CHECK(fight.end_turn().has_value());
    CHECK(fight.state().next_action.grab);
    return fight.end_turn().value_or(EnemyTurn{});
}

} // namespace

TEST_CASE("the grab takes one of the 5 new cards, and it comes back one turn later") {
    Fight fight(1);
    const EnemyTurn grab = end_the_turn_of_the_grab(fight);
    REQUIRE(grab.taken.has_value());
    CHECK(*grab.taken < 5);
    CHECK(fight.state().hand.size() == 4);
    REQUIRE(fight.state().held_card.has_value());
    const std::string_view held = fight.state().held_card->id;

    const auto next = fight.end_turn();
    REQUIRE(next.has_value());
    CHECK(!next->taken);
    CHECK(!fight.state().held_card);
    REQUIRE(fight.state().hand.size() == 6);
    CHECK(fight.state().hand.back().id == held);
}

TEST_CASE("the grab also takes a card when the block stopped all of its damage") {
    Fight fight(1);
    REQUIRE(fight.end_turn().has_value());
    REQUIRE(count(fight.state().hand, "coin_shield") >= 1);
    CHECK(fight.play(place(fight, "coin_shield"), off_beat));
    const auto turn = fight.end_turn();
    REQUIRE(turn.has_value());
    CHECK(turn->damage == 0);
    CHECK(turn->taken.has_value());
    CHECK(fight.state().hand.size() == 4);
}

TEST_CASE("each of the 5 places can lose its card to the grab") {
    std::vector<int> taken(5);
    for (std::uint64_t seed = 0; seed < 100; ++seed) {
        Fight fight(seed);
        const EnemyTurn grab = end_the_turn_of_the_grab(fight);
        const std::size_t place = grab.taken.value_or(5);
        REQUIRE(place < 5);
        ++taken[place];
    }
    for (const int times : taken) {
        CHECK(times > 0);
    }
}

namespace {

// The new cards of the next two turns. The player plays one card in each turn,
// but not Metronome, which can draw more cards.
std::vector<Card> draw_two_hands(Fight& fight) {
    std::vector<Card> seen;
    for (const int cards_left : {5, 0}) {
        const FightState& state = fight.state();
        CHECK(state.cards_left == cards_left);
        // The new cards are the first 5: a card that comes back is the last.
        const std::ptrdiff_t drawn = state.held_card ? 4 : 5;
        seen.insert(seen.end(), state.hand.begin(), state.hand.begin() + drawn);
        if (state.held_card) {
            seen.push_back(*state.held_card);
        }
        fight.play(place(fight, "metronome") == 0 ? 1 : 0, off_beat);
        CHECK(fight.end_turn().has_value());
    }
    return seen;
}

} // namespace

// With 10 cards and 5 in a turn, two turns show each card one time.
TEST_CASE("the used cards are mixed again, and no card gets lost or doubled") {
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        Fight fight(seed);
        for (int rounds = 0; rounds < 3; ++rounds) {
            const std::vector<Card> seen = draw_two_hands(fight);
            CHECK(seen.size() == 10);
            CHECK(count(seen, "quick_jab") == 5);
            CHECK(count(seen, "coin_shield") == 4);
            CHECK(count(seen, "metronome") == 1);
        }
    }
}

TEST_CASE(
    "when the draw pile gets empty in a draw, the used cards are mixed and the draw goes on") {
    const std::array<PackRow, 1> seven{{{.card = cards::coin_shield, .count = 7}}};
    Fight fight(1, seven);
    CHECK(fight.state().cards_left == 2);
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().hand.size() == 5);
    CHECK(fight.state().cards_left == 2);
}

TEST_CASE("a pack with less than 5 cards gives a smaller hand") {
    const std::array<PackRow, 1> two{{{.card = cards::coin_shield, .count = 2}}};
    Fight fight(1, two);
    CHECK(fight.state().hand.size() == 2);
    CHECK(fight.state().cards_left == 0);
    CHECK(fight.end_turn().has_value());
    CHECK(fight.state().hand.size() == 2);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).taken.has_value());
    CHECK(fight.state().hand.size() == 1);
}

TEST_CASE("the enemy takes nothing from a player with no cards") {
    Fight fight(1, {});
    CHECK(fight.state().hand.empty());
    const EnemyTurn grab = end_the_turn_of_the_grab(fight);
    CHECK(!grab.taken);
    CHECK(!fight.state().held_card);
}

namespace {

// All that a fight showed, in one text.
std::string story(const Fight& fight) {
    const FightState& state = fight.state();
    std::string text = std::format("{}/{}/{}:", state.player_health, state.enemy_health,
                                   state.held_card ? state.held_card->id : "");
    for (const Card& card : state.hand) {
        text += std::format(" {}", card.id);
    }
    return text;
}

// Plays a fight as a careful player does who never presses on the beat: enough
// shields for the next action, then attacks. Gives the story of each turn.
std::vector<std::string> play_a_fight(Fight& fight) {
    std::vector<std::string> turns{story(fight)};
    while (fight.state().outcome == Outcome::open) {
        while (fight.state().block < fight.state().next_action.damage &&
               fight.play(place(fight, "coin_shield"), off_beat)) {
        }
        play_all(fight, "quick_jab");
        play_all(fight, "coin_shield");
        play_all(fight, "metronome");
        fight.end_turn();
        turns.push_back(story(fight));
    }
    return turns;
}

} // namespace

// Each compiler and each computer must give this fight.
TEST_CASE("a whole fight with a fixed seed") {
    const std::vector<std::string> expected{
        "50/50/: quick_jab quick_jab coin_shield coin_shield quick_jab",
        "50/44/: quick_jab coin_shield metronome quick_jab coin_shield",
        "50/32/coin_shield: coin_shield quick_jab quick_jab metronome",
        "49/20/: coin_shield coin_shield quick_jab quick_jab quick_jab coin_shield",
        "49/8/: coin_shield coin_shield coin_shield coin_shield quick_jab",
        "49/2/quick_jab: metronome quick_jab quick_jab quick_jab",
        "49/0/quick_jab: metronome quick_jab quick_jab",
    };
    Fight fight(7);
    CHECK(play_a_fight(fight) == expected);
    CHECK(fight.state().outcome == Outcome::won);
    Fight other(8);
    CHECK(play_a_fight(other) != expected);
}

TEST_CASE("a careful player wins each of 200 fights in at most 10 turns") {
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        Fight fight(seed);
        CHECK(play_a_fight(fight).size() <= 10);
        CHECK(fight.state().outcome == Outcome::won);
    }
}

namespace {

// A pack with only this card.
constexpr std::array<PackRow, 1> pack_of(const Card& card, int count = 10) {
    return {{{.card = card, .count = count}}};
}

PlayedCard play(Fight& fight, std::size_t place, bool press) {
    const std::optional<PlayedCard> played = fight.play(place, press);
    CHECK(played.has_value());
    return played.value_or(PlayedCard{});
}

} // namespace

TEST_CASE("Quick jab on the beat does 3 more damage") {
    Fight fight(1, pack_of(cards::quick_jab));
    const PlayedCard played = play(fight, 0, on_beat);
    CHECK(fight.state().enemy_health == 41);
    CHECK(played.damage == 9);
    CHECK(played.on_beat);
    CHECK(!played.overdrive);
    const PlayedCard missed = play(fight, 0, off_beat);
    CHECK(fight.state().enemy_health == 35);
    CHECK(missed.damage == 6);
    CHECK(!missed.on_beat);
}

TEST_CASE("Coin shield on the beat gives 3 more block") {
    Fight fight(1, pack_of(cards::coin_shield));
    CHECK(play(fight, 0, on_beat).damage == 0);
    CHECK(fight.state().block == 8);
    CHECK(fight.state().enemy_health == 50);
}

TEST_CASE("the lamps count the cards on the beat in a row, also into the next turn") {
    Fight fight(1, pack_of(cards::coin_shield));
    play(fight, 0, on_beat);
    CHECK(fight.state().lamps == 1);
    play(fight, 0, on_beat);
    CHECK(fight.state().lamps == 2);
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().lamps == 2);
    play(fight, 0, on_beat);
    CHECK(fight.state().lamps == 3);
}

TEST_CASE("a card that misses the beat turns all lamps off") {
    Fight fight(1, pack_of(cards::coin_shield));
    play(fight, 0, on_beat);
    play(fight, 0, on_beat);
    play(fight, 0, off_beat);
    CHECK(fight.state().lamps == 0);
    CHECK(fight.state().block == 8 + 8 + 5);
}

TEST_CASE(
    "the fourth card on the beat is an overdrive: its bonus counts twice, and the lamps start "
    "again") {
    Fight attack(1, pack_of(cards::quick_jab));
    Fight defence(1, pack_of(cards::coin_shield));
    for (Fight* const fight : {&attack, &defence}) {
        for (int plays = 0; plays < 3; ++plays) {
            CHECK(!play(*fight, 0, on_beat).overdrive);
        }
        REQUIRE(fight->end_turn().has_value());
        CHECK(play(*fight, 0, on_beat).overdrive);
        CHECK(fight->state().lamps == 0);
    }
    CHECK(attack.state().enemy_health == 50 - 9 - 9 - 9 - 12);
    CHECK(defence.state().block == 11);
    CHECK(attack.state().overdrives == 1);
    // The card after the overdrive is the first of a new row.
    const PlayedCard next = play(attack, 0, on_beat);
    CHECK(!next.overdrive);
    CHECK(next.damage == 9);
    CHECK(attack.state().lamps == 1);
}

namespace {

// Metronome is the only card of its kind in the hand, at any place of it.
constexpr std::array<PackRow, 2> metronome_pack{
    {
        {.card = cards::quick_jab, .count = 4},
        {.card = cards::metronome, .count = 1},
    },
};

} // namespace

TEST_CASE("after Metronome, the next card counts as on the beat, and the one after it does not") {
    Fight fight(1, metronome_pack);
    const PlayedCard metronome = play(fight, place(fight, "metronome"), off_beat);
    CHECK(!metronome.on_beat);
    CHECK(fight.state().next_on_beat);
    CHECK(fight.state().lamps == 0);
    const PlayedCard next = play(fight, 0, off_beat);
    CHECK(next.on_beat);
    CHECK(next.damage == 9);
    CHECK(fight.state().lamps == 1);
    CHECK(!fight.state().next_on_beat);
    CHECK(play(fight, 0, off_beat).damage == 6);
    CHECK(fight.state().lamps == 0);
}

TEST_CASE("a fight counts the cards that counted as on the beat, also the one after Metronome") {
    const std::array<PackRow, 1> jabs{{{.card = cards::quick_jab, .count = 20}}};
    Fight fight(1, jabs);
    CHECK(fight.state().cards_on_beat == 0);
    play(fight, 0, on_beat);
    play(fight, 0, off_beat);
    play(fight, 0, on_beat);
    CHECK(fight.state().cards_on_beat == 2);
    // There is no energy left for this card.
    CHECK(!fight.play(0, on_beat).has_value());
    CHECK(fight.state().cards_on_beat == 2);
    fight.end_turn();
    CHECK(fight.state().cards_on_beat == 2);
    // The overdrive counts as one card.
    for (int card = 0; card < 3; ++card) {
        play(fight, 0, on_beat);
    }
    CHECK(fight.state().overdrives == 1);
    CHECK(fight.state().cards_on_beat == 5);

    Fight sure(1, metronome_pack);
    play(sure, place(sure, "metronome"), off_beat);
    play(sure, place(sure, "quick_jab"), off_beat);
    CHECK(sure.state().cards_on_beat == 1);
}

TEST_CASE("Metronome waits for the next card also into the next turn") {
    Fight fight(1, metronome_pack);
    play(fight, place(fight, "metronome"), off_beat);
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().next_on_beat);
    CHECK(play(fight, place(fight, "quick_jab"), off_beat).damage == 9);
}

TEST_CASE(
    "Metronome is a card too: a miss turns the lamps off, and a press on the beat lights one") {
    Fight fight(1, metronome_pack);
    play(fight, place(fight, "quick_jab"), on_beat);
    play(fight, place(fight, "quick_jab"), on_beat);
    CHECK(fight.state().lamps == 2);
    play(fight, place(fight, "metronome"), off_beat);
    CHECK(fight.state().lamps == 0);

    Fight other(1, metronome_pack);
    play(other, place(other, "metronome"), on_beat);
    CHECK(other.state().lamps == 1);
    CHECK(other.state().next_on_beat);
}

TEST_CASE("the card after Metronome can be the overdrive") {
    Fight fight(1, metronome_pack);
    play(fight, place(fight, "quick_jab"), on_beat);
    play(fight, place(fight, "quick_jab"), on_beat);
    play(fight, place(fight, "metronome"), on_beat);
    CHECK(fight.state().lamps == 3);
    const PlayedCard played = play(fight, place(fight, "quick_jab"), off_beat);
    CHECK(played.overdrive);
    CHECK(played.damage == 12);
}

namespace {

// The first fight that has Metronome in its first hand of the start pack.
Fight fight_with_metronome() {
    std::uint64_t seed = 0;
    while (count(Fight(seed).state().hand, "metronome") == 0) {
        ++seed;
    }
    return Fight(seed);
}

} // namespace

TEST_CASE("Metronome on the beat draws 1 card, and 2 cards as an overdrive") {
    Fight fight = fight_with_metronome();
    play(fight, place(fight, "metronome"), on_beat);
    CHECK(fight.state().hand.size() == 5);
    CHECK(fight.state().cards_left == 4);

    Fight other = fight_with_metronome();
    for (int plays = 0; plays < 3; ++plays) {
        play(other, place(other, "metronome") == 0 ? 1 : 0, on_beat);
    }
    CHECK(play(other, place(other, "metronome"), on_beat).overdrive);
    CHECK(other.state().hand.size() == 3);
    CHECK(other.state().cards_left == 3);

    Fight missed = fight_with_metronome();
    play(missed, place(missed, "metronome"), off_beat);
    CHECK(missed.state().hand.size() == 4);
    CHECK(missed.state().cards_left == 5);
}

// All other cards are in the hand, so the draw finds only the used cards.
TEST_CASE("Metronome does not draw itself") {
    Fight fight(1, metronome_pack);
    play(fight, place(fight, "metronome"), on_beat);
    CHECK(count(fight.state().hand, "metronome") == 0);
    CHECK(fight.state().hand.size() == 4);
    // It is with the used cards, so the next hand has it again.
    REQUIRE(fight.end_turn().has_value());
    CHECK(count(fight.state().hand, "metronome") == 1);

    // Used cards that are there are drawn.
    Fight other(1, metronome_pack);
    play(other, place(other, "quick_jab"), off_beat);
    play(other, place(other, "metronome"), on_beat);
    CHECK(count(other.state().hand, "quick_jab") == 4);
    CHECK(count(other.state().hand, "metronome") == 0);
}
