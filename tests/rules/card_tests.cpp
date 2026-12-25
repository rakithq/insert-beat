// The effect of each card, with and without the beat.
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::rules::Card;
using insert_beat::rules::CardKind;
using insert_beat::rules::Enemy;
using insert_beat::rules::EnemyAction;
using insert_beat::rules::EnemyHit;
using insert_beat::rules::EnemyTurn;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackOrder;
using insert_beat::rules::PackRow;
using insert_beat::rules::PlayedCard;
namespace cards = insert_beat::rules::cards;

namespace {

constexpr bool on_beat = true;
constexpr bool off_beat = false;

// This enemy does nothing, so a test sees only the cards.
constexpr std::array<EnemyAction, 1> nothing{};
constexpr Enemy quiet{.health = 200, .actions = nothing};

constexpr std::array<EnemyAction, 1> hits_of_10{{{.damage = 10}}};
constexpr Enemy rough{.health = 200, .actions = hits_of_10};

constexpr std::array<EnemyAction, 2> block_and_hit{{{.block = 8}, {.damage = 10}}};
constexpr Enemy guarded{.health = 200, .actions = block_and_hit};

// A fight with these cards in this order, and not mixed.
Fight fight_with(std::initializer_list<Card> pack, const Enemy& enemy = quiet) {
    std::vector<PackRow> rows;
    for (const Card& card : pack) {
        rows.push_back({.card = card, .count = 1});
    }
    return Fight(1, rows, enemy, PackOrder::written);
}

// Plays the first card of the hand with this name.
PlayedCard play(Fight& fight, const Card& card, bool press) {
    const std::vector<Card>& hand = fight.state().hand;
    const auto found = std::ranges::find(hand, std::string_view(card.id), &Card::id);
    const std::optional<PlayedCard> played =
        fight.play(static_cast<std::size_t>(found - hand.begin()), press);
    CHECK(played.has_value());
    return played.value_or(PlayedCard{});
}

int count(const Fight& fight, const Card& card) {
    return static_cast<int>(
        std::ranges::count(fight.state().hand, std::string_view(card.id), &Card::id));
}

// The names of the cards, with a space between them.
std::string names(const std::vector<Card>& hand) {
    std::string text;
    for (const Card& card : hand) {
        text += std::format("{}{}", text.empty() ? "" : " ", card.id);
    }
    return text;
}

// The damage of each hit, with a space between them.
std::string damages(const PlayedCard& played) {
    std::string text;
    for (const EnemyHit& hit : played.hits) {
        text += std::format("{}{}", text.empty() ? "" : " ", hit.damage);
    }
    return text;
}

// How the next card is played.
enum class Press : std::uint8_t { missed, hit, overdrive };

// What a card changed. The energy does not have the cost of the card in it.
struct Change {
    // NOLINTNEXTLINE(readability-redundant-member-init): GCC warns without it.
    std::string hits{};
    int block = 0;
    int energy = 0;
    int cards = 0;
    bool operator==(const Change&) const = default;
};

// Plays the card at the end of a hand with three cards that cost nothing.
Change change_of(const Card& card, Press press) {
    const Card& free = cards::side_step;
    const Card& other = cards::quick_jab;
    Fight fight = fight_with(
        {free, free, free, card, other, other, other, other, other, other, other, other, other});
    for (int lamps = 0; lamps < 3; ++lamps) {
        play(fight, free, press == Press::overdrive);
    }
    const FightState before = fight.state();
    const PlayedCard played = play(fight, card, press != Press::missed);
    CHECK(played.on_beat == (press != Press::missed));
    CHECK(played.overdrive == (press == Press::overdrive));
    const FightState& after = fight.state();
    CHECK(before.enemy_health - after.enemy_health == played.damage);
    return {
        .hits = damages(played),
        .block = after.block - before.block,
        .energy = after.energy - before.energy + card.energy,
        .cards = static_cast<int>(after.hand.size()) - static_cast<int>(before.hand.size()) + 1,
    };
}

struct Row {
    Card card;
    int energy = 0;
    Change missed;
    Change hit;
    Change overdrive;
};

} // namespace

TEST_CASE("the numbers of each card for a miss, a card on the beat and an overdrive") {
    // NOLINTBEGIN(modernize-use-designated-initializers,readability-trailing-comma): a
    // table with more names is hard to read, and the second check reads {}, wrongly.
    // clang-format off
    const std::vector<Row> rows{
        {cards::quick_jab,     1, {.hits = "6"},     {.hits = "9"},             {.hits = "12"}},
        {cards::button_mash,   1, {.hits = "2 2 2"}, {.hits = "2 2 2 2"},       {.hits = "2 2 2 2 2"}},
        {cards::double_tap,    1, {.hits = "4 4"},   {.hits = "5 5"},           {.hits = "6 6"}},
        {cards::combo_starter, 1, {.hits = "5"},     {.hits = "5", .cards = 1}, {.hits = "5", .cards = 2}},
        {cards::token_toss,    0, {.hits = "4"},     {.hits = "7"},             {.hits = "10"}},
        {cards::heavy_kick,    2, {.hits = "13"},    {.hits = "19"},            {.hits = "25"}},
        {cards::laser,         2, {.hits = "10"},    {.hits = "14"},            {.hits = "18"}},
        {cards::final_round,   3, {.hits = "20"},    {.hits = "30"},            {.hits = "40"}},
        {cards::coin_shield,   1, {.block = 5},      {.block = 8},              {.block = 11}},
        {cards::side_step,     0, {.block = 3},      {.block = 5},              {.block = 7}},
        {cards::screen_saver,  1, {.block = 6},      {.block = 6, .cards = 1},  {.block = 6, .cards = 2}},
        {cards::tilt_guard,    2, {.block = 12},     {.block = 17},             {.block = 22}},
        {cards::extra_life,    1, {},                {},                        {}},
        {cards::metronome,     0, {},                {.cards = 1},              {.cards = 2}},
        {cards::drum_fill,     1, {.cards = 2},      {.energy = 1, .cards = 2}, {.energy = 2, .cards = 2}},
        {cards::remix,         1, {},                {.cards = 1},              {.cards = 2}},
        {cards::hold_the_note, 1, {},                {.block = 4},              {.block = 8}},
        {cards::high_score,    2, {},                {},                        {}},
        {cards::bass_boost,    2, {},                {},                        {}},
        {cards::neon_glow,     1, {},                {},                        {}},
    };
    // clang-format on
    // NOLINTEND(modernize-use-designated-initializers,readability-trailing-comma)
    REQUIRE(rows.size() == cards::all.size());
    for (const Row& row : rows) {
        std::printf("  %s\n", row.card.id);
        CHECK(row.card.energy == row.energy);
        CHECK(change_of(row.card, Press::missed) == row.missed);
        CHECK(change_of(row.card, Press::hit) == row.hit);
        CHECK(change_of(row.card, Press::overdrive) == row.overdrive);
    }
}

TEST_CASE("there are 20 cards with 20 names, and the name finds the card") {
    std::set<std::string_view> found;
    for (const Card& card : cards::all) {
        found.insert(card.id);
        const std::optional<Card> same = cards::find(card.id);
        REQUIRE(same.has_value());
        CHECK(std::string_view(same->id) == card.id);
    }
    CHECK(found.size() == 20);
    CHECK(std::ranges::count(cards::all, CardKind::attack, &Card::kind) == 8);
    CHECK(std::ranges::count(cards::all, CardKind::defence, &Card::kind) == 5);
    CHECK(std::ranges::count(cards::all, CardKind::rhythm, &Card::kind) == 4);
    CHECK(std::ranges::count(cards::all, CardKind::power, &Card::kind) == 3);
    CHECK(!cards::find("no_such_card"));
    CHECK(!cards::find(""));
}

TEST_CASE("a pack that is not mixed gives its cards in the written order") {
    const std::array<PackRow, 3> pack{
        {
            {.card = cards::laser, .count = 1},
            {.card = cards::remix, .count = 2},
            {.card = cards::neon_glow, .count = 4},
        },
    };
    const Fight fight(7, pack, quiet, PackOrder::written);
    CHECK(names(fight.state().hand) == "laser remix remix neon_glow neon_glow");
    CHECK(fight.state().cards_left == 2);
}

TEST_CASE("the fight takes its enemy from the caller") {
    Fight fight(1, {}, guarded);
    CHECK(fight.state().enemy_health == 200);
    CHECK(fight.state().next_action.block == 8);
    CHECK(fight.state().next_action.damage == 0);
}

// The draw.

TEST_CASE("a hand has at most 10 cards, and the other ones stay in the draw pile") {
    const Card& fill = cards::drum_fill;
    const Card& jab = cards::quick_jab;
    Fight fight = fight_with({
        cards::metronome,
        fill,
        fill,
        fill,
        fill,
        fill,
        fill,
        fill,
        fill,
        fill,
        jab,
        jab,
        jab,
        jab,
        jab,
        jab,
        jab,
    });
    play(fight, cards::metronome, off_beat);
    // Each one costs 1 energy, gives it back on the beat, and draws 2 cards.
    for (const std::size_t cards_in_hand : {5U, 6U, 7U, 8U, 9U, 10U}) {
        play(fight, fill, on_beat);
        CHECK(fight.state().hand.size() == cards_in_hand);
    }
    CHECK(fight.state().cards_left == 0);

    // With 9 cards after the play, only one more fits.
    Fight full = fight_with({
        fill, fill, fill, fill, fill, fill, fill, fill, jab, jab,
        jab,  jab,  jab,  jab,  jab,  jab,  jab,  jab,  jab,
    });
    for (int plays = 0; plays < 5; ++plays) {
        play(full, fill, on_beat);
    }
    CHECK(full.state().hand.size() == 10);
    CHECK(full.state().cards_left == 4);
    play(full, fill, on_beat);
    CHECK(full.state().hand.size() == 10);
    CHECK(full.state().cards_left == 3);
}

TEST_CASE("a full hand does not mix the used cards") {
    std::vector<PackRow> pack{
        {.card = cards::drum_fill, .count = 7},
        {.card = cards::remix, .count = 1},
        {.card = cards::quick_jab, .count = 9},
        {.card = cards::coin_shield, .count = 10},
    };
    Fight fight(1, pack, quiet, PackOrder::written);
    for (int plays = 0; plays < 7; ++plays) {
        play(fight, cards::drum_fill, on_beat);
    }
    CHECK(fight.state().hand.size() == 10);
    CHECK(fight.state().cards_left == 10);
    // It wants 11 cards, and the draw pile has the 10 that fit.
    CHECK(play(fight, cards::remix, on_beat).overdrive);
    CHECK(count(fight, cards::coin_shield) == 10);
    CHECK(fight.state().cards_left == 0);
}

TEST_CASE("a card does not draw itself, also when no other card is there") {
    for (const Card& card : {
             cards::combo_starter,
             cards::screen_saver,
             cards::metronome,
             cards::drum_fill,
             cards::remix,
         }) {
        Fight fight = fight_with({card});
        play(fight, card, on_beat);
        CHECK(fight.state().hand.empty());
        // It is with the used cards.
        CHECK(fight.end_turn().has_value());
        CHECK(count(fight, card) == 1);
    }
}

// Remix.

TEST_CASE("Remix changes the other cards of the hand for the same number of new ones") {
    const Card& jab = cards::quick_jab;
    const Card& shield = cards::coin_shield;
    Fight fight =
        fight_with({jab, cards::remix, jab, jab, jab, shield, shield, shield, shield, shield});
    play(fight, cards::remix, off_beat);
    CHECK(fight.state().hand.size() == 4);
    CHECK(count(fight, shield) == 4);
    CHECK(fight.state().cards_left == 1);
}

TEST_CASE("Remix takes the used cards before the cards of the old hand") {
    const Card& jab = cards::quick_jab;
    const Card& step = cards::side_step;
    const Card& shield = cards::coin_shield;
    // One new card is left to draw, and two cards are used.
    Fight fight = fight_with({step, step, cards::remix, jab, jab, shield});
    play(fight, step, off_beat);
    play(fight, step, off_beat);
    play(fight, cards::remix, on_beat);
    CHECK(fight.state().hand.size() == 3);
    CHECK(count(fight, shield) == 1);
    CHECK(count(fight, step) == 2);
    CHECK(count(fight, jab) == 0);
    // The old hand is used now, so the next turn finds it.
    CHECK(fight.state().cards_left == 0);
    CHECK(fight.end_turn().has_value());
    CHECK(fight.state().hand.size() == 5);
    CHECK(fight.state().cards_left == 1);
}

TEST_CASE("Remix gives cards of the old hand back only when no other card is left") {
    const Card& jab = cards::quick_jab;
    Fight fight = fight_with({cards::remix, jab, jab, jab, jab, cards::laser});
    play(fight, cards::remix, on_beat);
    CHECK(fight.state().hand.size() == 5);
    CHECK(count(fight, cards::laser) == 1);
    CHECK(count(fight, jab) == 4);
    CHECK(count(fight, cards::remix) == 0);
}

TEST_CASE("Remix also stops at 10 cards, and alone in the hand it draws only its bonus") {
    const Card& fill = cards::drum_fill;
    const Card& jab = cards::quick_jab;
    const Card& remix = cards::remix;
    Fight fight = fight_with({
        fill, fill, fill, fill, fill, remix, remix, remix, remix, remix, jab, jab,
        jab,  jab,  jab,  jab,  jab,  jab,   jab,   jab,   jab,   jab,   jab,
    });
    for (int plays = 0; plays < 5; ++plays) {
        play(fight, fill, on_beat);
    }
    CHECK(fight.state().hand.size() == 10);
    // 9 other cards and 1 for the beat, and then 9 again with no bonus.
    play(fight, remix, on_beat);
    CHECK(fight.state().hand.size() == 10);

    Fight alone = fight_with(
        {remix, cards::side_step, cards::side_step, cards::side_step, cards::side_step, jab, jab});
    for (int plays = 0; plays < 4; ++plays) {
        play(alone, cards::side_step, off_beat);
    }
    play(alone, remix, on_beat);
    CHECK(names(alone.state().hand) == "quick_jab");
}

// Hold the note.

TEST_CASE("after Hold the note, a miss turns no lamp off until the end of the turn") {
    const Card& step = cards::side_step;
    Fight fight = fight_with(
        {step, step, cards::hold_the_note, step, step, step, step, step, step, step, step});
    play(fight, step, on_beat);
    play(fight, step, on_beat);
    CHECK(!fight.state().lamps_safe);
    // It protects its own miss too.
    const PlayedCard held = play(fight, cards::hold_the_note, off_beat);
    CHECK(!held.on_beat);
    CHECK(fight.state().lamps_safe);
    CHECK(fight.state().lamps == 2);
    CHECK(!play(fight, step, off_beat).on_beat);
    CHECK(fight.state().lamps == 2);
    // A card on the beat still lights a lamp.
    play(fight, step, on_beat);
    CHECK(fight.state().lamps == 3);
    REQUIRE(fight.end_turn().has_value());
    CHECK(!fight.state().lamps_safe);
    CHECK(fight.state().lamps == 3);
    play(fight, step, off_beat);
    CHECK(fight.state().lamps == 0);
}

// Extra life.

TEST_CASE("Extra life gives 4 health, 7 on the beat and 10 as an overdrive, and up to 50") {
    for (const auto [presses_before, press, health] :
         {std::array{0, 0, 4}, std::array{0, 1, 7}, std::array{3, 1, 10}}) {
        const Card& step = cards::side_step;
        Fight fight = fight_with(
            {
                step,
                step,
                step,
                step,
                step,
                step,
                step,
                step,
                cards::extra_life,
                step,
                step,
                step,
                step,
                step,
                step,
            },
            rough);
        REQUIRE(fight.end_turn().has_value());
        CHECK(fight.state().player_health == 40);
        for (int plays = 0; plays < presses_before; ++plays) {
            play(fight, step, on_beat);
        }
        CHECK(play(fight, cards::extra_life, press == 1).health == health);
        CHECK(fight.state().player_health == 40 + health);
        CHECK(fight.state().energy == 2);
    }
    const std::array<EnemyAction, 1> tap{{{.damage = 2}}};
    Fight fight =
        fight_with({cards::extra_life, cards::extra_life}, {.health = 200, .actions = tap});
    CHECK(play(fight, cards::extra_life, on_beat).health == 0);
    CHECK(fight.state().player_health == 50);
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().player_health == 48);
    CHECK(play(fight, cards::extra_life, on_beat).health == 2);
    CHECK(fight.state().player_health == 50);
}

TEST_CASE("Extra life and the power cards leave the fight, and two of them each work once") {
    for (const Card& card :
         {cards::extra_life, cards::high_score, cards::bass_boost, cards::neon_glow}) {
        Fight fight = fight_with({card, card, cards::side_step});
        for (const int left : {1, 0}) {
            play(fight, card, off_beat);
            for (int turns = 0; turns < 3; ++turns) {
                REQUIRE(fight.end_turn().has_value());
                CHECK(count(fight, card) == left);
                CHECK(count(fight, cards::side_step) == 1);
            }
        }
    }
}

// Powers.

TEST_CASE("High score adds its damage to each hit of an attack until the end of the fight") {
    const Card& step = cards::side_step;
    Fight fight = fight_with({
        cards::high_score,
        cards::button_mash,
        step,
        step,
        step,
        cards::high_score,
        cards::quick_jab,
        step,
        step,
        step,
    });
    CHECK(play(fight, cards::high_score, off_beat).hits.empty());
    CHECK(fight.state().powers.attack_damage == 2);
    CHECK(damages(play(fight, cards::button_mash, off_beat)) == "4 4 4");
    CHECK(play(fight, step, off_beat).hits.empty());
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().powers.attack_damage == 2);
    // The second one adds 2, and 1 for the beat.
    play(fight, cards::high_score, on_beat);
    CHECK(fight.state().powers.attack_damage == 5);
    CHECK(damages(play(fight, cards::quick_jab, off_beat)) == "11");
}

TEST_CASE("a power card gives its bonus for the beat, and twice as an overdrive") {
    for (const auto [presses_before, power] : {std::array{0, 3}, std::array{3, 4}}) {
        const Card& step = cards::side_step;
        for (const Card& card : {cards::high_score, cards::bass_boost, cards::neon_glow}) {
            Fight fight = fight_with({step, step, step, card});
            for (int plays = 0; plays < presses_before; ++plays) {
                play(fight, step, on_beat);
            }
            play(fight, card, on_beat);
            const auto [attack_damage, beat_damage, turn_block] = fight.state().powers;
            CHECK(attack_damage + beat_damage + turn_block == power);
        }
    }
}

TEST_CASE("with Bass boost, each card on the beat does one more hit after its own hits") {
    const Card& step = cards::side_step;
    Fight fight = fight_with({cards::bass_boost, step, step, step, cards::double_tap});
    // Not for its own card.
    CHECK(play(fight, cards::bass_boost, on_beat).hits.empty());
    CHECK(fight.state().powers.beat_damage == 3);
    CHECK(play(fight, step, off_beat).hits.empty());
    CHECK(damages(play(fight, step, on_beat)) == "3");
    CHECK(fight.state().block == 3 + 5);
    CHECK(damages(play(fight, cards::double_tap, on_beat)) == "5 5 3");
}

TEST_CASE("an overdrive does not double the hit of Bass boost, and High score does not change it") {
    const Card& step = cards::side_step;
    Fight fight = fight_with({
        cards::bass_boost,
        step,
        step,
        step,
        step,
        cards::high_score,
        cards::quick_jab,
        step,
        step,
        step,
        step,
    });
    play(fight, cards::bass_boost, off_beat);
    REQUIRE(fight.end_turn().has_value());
    play(fight, cards::high_score, off_beat);
    for (int plays = 0; plays < 3; ++plays) {
        CHECK(damages(play(fight, step, on_beat)) == "2");
    }
    const PlayedCard played = play(fight, cards::quick_jab, on_beat);
    CHECK(played.overdrive);
    CHECK(damages(played) == "14 2");
    CHECK(played.hits.back().from_bass);
    CHECK(!played.hits.front().from_bass);
}

TEST_CASE("the card after Metronome counts as on the beat for Bass boost too") {
    Fight fight = fight_with({cards::bass_boost, cards::metronome, cards::side_step});
    play(fight, cards::bass_boost, off_beat);
    play(fight, cards::metronome, off_beat);
    CHECK(damages(play(fight, cards::side_step, off_beat)) == "2");
}

TEST_CASE("Neon glow gives its block at the start of each turn, from the next turn on") {
    Fight fight = fight_with({cards::neon_glow, cards::neon_glow, cards::side_step}, rough);
    play(fight, cards::neon_glow, off_beat);
    CHECK(fight.state().block == 0);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).damage == 10);
    CHECK(fight.state().block == 2);
    play(fight, cards::side_step, off_beat);
    CHECK(fight.state().block == 5);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).damage == 5);
    CHECK(fight.state().block == 2);
    play(fight, cards::neon_glow, on_beat);
    CHECK(fight.state().block == 2);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).damage == 8);
    CHECK(fight.state().block == 5);
}

// Energy.

TEST_CASE("Drum fill can give more than 3 energy, but only in this turn") {
    const Card& step = cards::side_step;
    Fight fight = fight_with({step, step, step, cards::drum_fill, step});
    for (int plays = 0; plays < 3; ++plays) {
        play(fight, step, on_beat);
    }
    CHECK(play(fight, cards::drum_fill, on_beat).overdrive);
    CHECK(fight.state().energy == 4);
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().energy == 3);
}

// The block of the enemy.

TEST_CASE("the block of the enemy stops hits in the next turn, and then it is gone") {
    const Card& jab = cards::quick_jab;
    Fight fight = fight_with({jab, jab, jab, jab, jab}, guarded);
    CHECK(fight.state().enemy_block == 0);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).damage == 0);
    CHECK(fight.state().enemy_block == 8);
    CHECK(fight.state().player_health == 50);
    const PlayedCard first = play(fight, jab, off_beat);
    CHECK(first.damage == 0);
    REQUIRE(first.hits.size() == 1);
    CHECK(first.hits.front().damage == 0);
    CHECK(first.hits.front().blocked == 6);
    CHECK(fight.state().enemy_block == 2);
    const PlayedCard second = play(fight, jab, off_beat);
    CHECK(second.damage == 4);
    CHECK(second.hits.front().blocked == 2);
    CHECK(fight.state().enemy_block == 0);
    CHECK(fight.state().enemy_health == 196);

    // The next one is gone at the end of the turn, also when no hit came.
    REQUIRE(fight.end_turn().has_value());
    REQUIRE(fight.end_turn().has_value());
    CHECK(fight.state().enemy_block == 8);
    CHECK(fight.end_turn().value_or(EnemyTurn{}).damage == 10);
    CHECK(fight.state().enemy_block == 0);
}

TEST_CASE("the block of the enemy counts for each hit, and for Bass boost") {
    Fight fight = fight_with({cards::bass_boost, cards::double_tap, cards::side_step}, guarded);
    play(fight, cards::bass_boost, off_beat);
    REQUIRE(fight.end_turn().has_value());
    // 5 + 5 + 2 damage against a block of 8.
    CHECK(damages(play(fight, cards::double_tap, on_beat)) == "0 2 2");
    CHECK(fight.state().enemy_block == 0);
}

TEST_CASE("Laser goes through the block of the enemy and does not change it") {
    Fight fight = fight_with({cards::laser, cards::bass_boost, cards::side_step}, guarded);
    play(fight, cards::bass_boost, off_beat);
    REQUIRE(fight.end_turn().has_value());
    const PlayedCard played = play(fight, cards::laser, on_beat);
    // The hit of Bass boost does not.
    CHECK(damages(played) == "14 0");
    CHECK(played.hits.front().blocked == 0);
    CHECK(fight.state().enemy_block == 6);
    CHECK(fight.state().enemy_health == 186);
}

// The end.

TEST_CASE("after the last hit nothing more of the card happens") {
    constexpr Enemy weak{.health = 5, .actions = nothing};
    Fight mash = fight_with({cards::button_mash}, weak);
    CHECK(damages(play(mash, cards::button_mash, on_beat)) == "2 2 1");
    CHECK(mash.state().outcome == Outcome::won);

    Fight combo = fight_with(
        {
            cards::combo_starter,
            cards::side_step,
            cards::side_step,
            cards::side_step,
            cards::side_step,
            cards::side_step,
        },
        weak);
    play(combo, cards::combo_starter, on_beat);
    CHECK(combo.state().outcome == Outcome::won);
    CHECK(combo.state().hand.size() == 4);
    CHECK(combo.state().cards_left == 1);

    // The hit of Bass boost comes before the other effects.
    constexpr Enemy weaker{.health = 2, .actions = nothing};
    for (const Card& card : {cards::side_step, cards::drum_fill}) {
        Fight bass = fight_with({cards::bass_boost, card, cards::side_step}, weaker);
        play(bass, cards::bass_boost, off_beat);
        CHECK(damages(play(bass, card, on_beat)) == "2");
        CHECK(bass.state().outcome == Outcome::won);
        CHECK(bass.state().block == 0);
        CHECK(bass.state().energy == 1 - card.energy);
    }
}
