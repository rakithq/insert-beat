// These tests play fights many times. They protect the promises of the design: the
// game is fair for a player who never hits the beat, the beat makes it easier, and a
// new card is no trap. A change of the numbers that breaks this must
// not go unseen.
//
// They also print tables, which show if a card is much too weak or too strong:
//
//   insert_beat_rules_tests tables
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/random.hpp"
#include "simulated_players.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

using insert_beat::rules::Card;
using insert_beat::rules::Enemy;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackOrder;
using insert_beat::rules::PackRow;
using insert_beat::rules::Random;
using insert_beat::test::CarefulPlayer;
using insert_beat::test::CarelessPlayer;
namespace cards = insert_beat::rules::cards;
namespace enemies = insert_beat::rules::enemies;

namespace {

constexpr int fight_count = 300;

std::optional<std::size_t> find(const FightState& state, std::string_view id) {
    const auto card = std::ranges::find_if(state.hand, [&](const Card& in_hand) {
        return in_hand.id == id && in_hand.energy <= state.energy;
    });
    if (card == state.hand.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(card - state.hand.begin());
}

// Blocks what the enemy does next, and then hits.
std::optional<std::size_t> careful_choice(const FightState& state) {
    if (const auto metronome = find(state, "metronome")) {
        return metronome;
    }
    const auto jab = find(state, "quick_jab");
    const auto shield = find(state, "coin_shield");
    return shield && (!jab || state.block < state.next_action.damage) ? shield : jab;
}

// Always takes the first card, as a player who only presses Enter.
std::optional<std::size_t> first_choice(const FightState& state) {
    const auto card = std::ranges::find_if(
        state.hand, [&](const Card& in_hand) { return in_hand.energy <= state.energy; });
    if (card == state.hand.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(card - state.hand.begin());
}

struct Result {
    int won = 0;
    int turns = 0;
    // The sum of all fights, and the lowest of one fight.
    int health = 0;
    int lowest_health = 0;
};

using Choice = std::optional<std::size_t> (*)(const FightState& state);

Result play_fights(Choice choose, bool on_beat) {
    Result result;
    result.lowest_health = Fight(0).state().player_health;
    for (int seed = 0; seed < fight_count; ++seed) {
        Fight fight(static_cast<std::uint64_t>(seed));
        while (fight.state().outcome == Outcome::open) {
            if (const auto place = choose(fight.state())) {
                CHECK(fight.play(*place, on_beat).has_value());
            } else {
                CHECK(fight.end_turn().has_value());
                ++result.turns;
            }
        }
        result.won += fight.state().outcome == Outcome::won ? 1 : 0;
        result.health += fight.state().player_health;
        result.lowest_health = std::min(result.lowest_health, fight.state().player_health);
    }
    return result;
}

} // namespace

TEST_CASE("a careful player who never hits the beat wins the first fight with much health left") {
    const Result result = play_fights(careful_choice, false);
    CHECK(result.won == fight_count);
    // The health goes with the player into the next fight.
    CHECK(result.lowest_health >= 25);
}

TEST_CASE("cards on the beat win the first fight sooner, and care keeps more health") {
    const Result off_beat = play_fights(careful_choice, false);
    const Result on_beat = play_fights(careful_choice, true);
    CHECK(on_beat.won == fight_count);
    CHECK(on_beat.turns * 10 < off_beat.turns * 8);
    CHECK(on_beat.health > off_beat.health);
    CHECK(play_fights(first_choice, false).health < off_beat.health);
}

namespace {

struct Averages {
    double won_percent = 0.0;
    double turns = 0.0;
    double health = 0.0;
    double overdrives = 0.0;
};

Averages average(std::span<const Averages> games) {
    Averages sum;
    for (const Averages& game : games) {
        sum.won_percent += game.won_percent;
        sum.turns += game.turns;
        sum.health += game.health;
        sum.overdrives += game.overdrives;
    }
    const auto count = static_cast<double>(games.size());
    return {
        .won_percent = sum.won_percent / count,
        .turns = sum.turns / count,
        .health = sum.health / count,
        .overdrives = sum.overdrives / count,
    };
}

// The debug builds are much slower, and there the tests look for errors in the code
// more than for wrong numbers.
#ifdef NDEBUG
constexpr std::uint64_t table_fight_count = 300;
constexpr std::uint64_t way_count = 1000;
constexpr double percent_of_chance = 0.0;
#else
constexpr std::uint64_t table_fight_count = 40;
constexpr std::uint64_t way_count = 100;
// With so few fights, one or two unlucky ones are a large part.
constexpr double percent_of_chance = 5.0;
#endif

// How many of 100 presses are on the beat.
constexpr std::array<int, 4> hit_percents{0, 40, 70, 95};

using Row = std::array<Averages, hit_percents.size()>;

// Someone who presses with no care for the beat hits the lit beats of the dance
// machine only half as often. The others know the beat, and wait for a lit one.
int percent_against(const Enemy& enemy, int percent) {
    return enemy.lights_two_beats && percent == 40 ? percent / 2 : percent;
}

template <typename Player>
Averages play_fight(Fight& fight, std::uint64_t seed, int random_percent) {
    const int percent = percent_against(fight.enemy(), random_percent);
    const Player player(static_cast<double>(percent) / 100.0);
    // The presses have their own numbers, so they do not change the cards.
    Random press(seed);
    // A fight that goes on for so long counts as lost.
    constexpr int most_turns = 60;
    Averages result{.turns = 1.0};
    while (fight.state().outcome == Outcome::open && result.turns <= most_turns) {
        const std::optional<std::size_t> place = player.choose(fight.state());
        if (!place) {
            fight.end_turn();
            result.turns += 1.0;
            continue;
        }
        const bool on_beat = press.below(100) < static_cast<std::uint32_t>(percent);
        const auto played = fight.play(*place, on_beat);
        result.overdrives += played && played->overdrive ? 1.0 : 0.0;
    }
    result.won_percent = fight.state().outcome == Outcome::won ? 100.0 : 0.0;
    result.health = fight.state().player_health;
    return result;
}

std::vector<PackRow> start_pack_with(std::span<const Card> more) {
    std::vector<PackRow> pack(insert_beat::rules::start_pack.begin(),
                              insert_beat::rules::start_pack.end());
    for (const Card& card : more) {
        pack.push_back({.card = card, .count = 1});
    }
    return pack;
}

bool is_in_start_pack(const Card& card) {
    return std::ranges::any_of(insert_beat::rules::start_pack, [&](const PackRow& row) {
        return std::string_view(row.card.id) == card.id;
    });
}

void print_row(const char* name, const Row& row) {
    std::printf("| %-22s |", name);
    for (const Averages& result : row) {
        std::printf(" %5.1f%% %4.1f %4.1f %3.1f |", result.won_percent, result.turns, result.health,
                    result.overdrives);
    }
    std::printf("\n");
}

// Many single fights of the careful player with the start pack and these cards.
Row play_enemy(const char* name, std::span<const Card> more, const Enemy& enemy) {
    const std::vector<PackRow> pack = start_pack_with(more);
    Row row;
    for (std::size_t kind = 0; kind < row.size(); ++kind) {
        std::vector<Averages> fights;
        fights.reserve(table_fight_count);
        for (std::uint64_t seed = 0; seed < table_fight_count; ++seed) {
            Fight fight(seed, pack, enemy);
            fights.push_back(play_fight<CarefulPlayer>(fight, seed, hit_percents.at(kind)));
        }
        row.at(kind) = average(fights);
    }
    print_row(name, row);
    return row;
}

void print_head(const char* title) {
    std::printf("\n%s. In each box: won, turns, health left, overdrives.\n", title);
    std::printf("| %-22s |", "Pack");
    for (const int percent : hit_percents) {
        std::printf(" %2d%% on the beat        |", percent);
    }
    std::printf("\n");
}

// Each kind of player against this enemy, who hits the beat more often than the one
// before.
void check_that_the_beat_helps(const Row& row) {
    for (std::size_t kind = 1; kind < row.size(); ++kind) {
        CHECK(row.at(kind).won_percent >= row.at(kind - 1).won_percent);
        CHECK(row.at(kind).turns < row.at(kind - 1).turns);
        CHECK(row.at(kind).health > row.at(kind - 1).health);
    }
}

void check_each_new_card(const Enemy& enemy, double least_won_with_no_beat) {
    print_head(enemy.id);
    const Row start = play_enemy("start pack", {}, enemy);
    check_that_the_beat_helps(start);
    CHECK(start.front().won_percent >= 98.0 - percent_of_chance);
    for (const Card& card : cards::all) {
        const Row row = play_enemy(card.id, std::array{card}, enemy);
        CHECK(row.front().won_percent >= least_won_with_no_beat - percent_of_chance);
        for (std::size_t kind = 1; kind < row.size(); ++kind) {
            CHECK(row.at(kind).won_percent >= 99.0 - percent_of_chance);
            // One more card makes the good ones of the pack a little rarer.
            CHECK(row.at(kind).health > start.at(kind).health - 5.0);
        }
    }
}

} // namespace

TEST_CASE("tables: the claw machine stays fair with each new card") {
    check_each_new_card(enemies::claw_machine, 100.0);
}

TEST_CASE("tables: the dance machine stays fair with each new card") {
    check_each_new_card(enemies::dance_machine, 99.0);
}

TEST_CASE("tables: the oldest machine stays fair with each new card") {
    check_each_new_card(enemies::oldest_machine, 93.0);
}

TEST_CASE("tables: no group of three new cards is a trap") {
    struct Pack {
        const char* name = "";
        std::array<Card, 3> more;
    };
    const std::array<Pack, 5> packs{
        {
            {
                .name = "+ strong attacks",
                .more = {cards::heavy_kick, cards::laser, cards::final_round},
            },
            {
                .name = "+ many small hits",
                .more = {cards::button_mash, cards::double_tap, cards::high_score},
            },
            {
                .name = "+ defence",
                .more = {cards::tilt_guard, cards::extra_life, cards::neon_glow},
            },
            {
                .name = "+ draw",
                .more = {cards::combo_starter, cards::drum_fill, cards::remix},
            },
            {
                .name = "+ beat",
                .more = {cards::token_toss, cards::hold_the_note, cards::bass_boost},
            },
        },
    };
    for (const Enemy& enemy : enemies::all) {
        print_head(enemy.id);
        for (const Pack& pack : packs) {
            const Row row = play_enemy(pack.name, pack.more, enemy);
            CHECK(row.front().won_percent >= 85.0 - percent_of_chance);
            CHECK(row.at(1).won_percent >= 98.0 - percent_of_chance);
        }
    }
}

namespace {

// The new cards from the best to the worst for a player with no beat, as the tables
// show them.
constexpr std::array<const char*, 17> best_cards{
    "neon_glow",  "tilt_guard", "screen_saver",  "side_step",  "high_score",    "extra_life",
    "token_toss", "double_tap", "final_round",   "heavy_kick", "laser",         "button_mash",
    "remix",      "drum_fill",  "combo_starter", "bass_boost", "hold_the_note",
};

enum class NewCards : std::uint8_t { none, random, best };

// Three other cards that are not in the start pack, as after a real fight.
std::array<Card, 3> offer_cards(Random& random) {
    std::array<Card, 3> offer;
    std::size_t count = 0;
    while (count < offer.size()) {
        const Card& card = cards::all.at(random.below(std::uint32_t{cards::all.size()}));
        const auto found = std::span(offer).first(count);
        if (!is_in_start_pack(card) && std::ranges::none_of(found, [&](const Card& other) {
                return std::string_view(other.id) == card.id;
            })) {
            offer.at(count++) = card;
        }
    }
    return offer;
}

Card choose_card(NewCards kind, Random& random) {
    const std::array<Card, 3> offer = offer_cards(random);
    if (kind == NewCards::random) {
        return offer.front();
    }
    return *std::ranges::min_element(offer, {}, [](const Card& card) {
        return std::ranges::find(best_cards, std::string_view(card.id)) - best_cards.begin();
    });
}

// The three fights in a row. The health goes on, 10 health come back after each
// fight, and the player gets one new card.
template <typename Player> Averages play_way(std::uint64_t seed, int percent, NewCards new_cards) {
    constexpr int health_after_a_fight = 10;
    Random card_choice(seed);
    std::vector<Card> more;
    int health = insert_beat::rules::most_health;
    Averages way;
    for (const Enemy& enemy : enemies::all) {
        // Each fight of each way has its own cards.
        const std::uint64_t fight_seed = (seed * enemies::all.size()) + more.size();
        Fight fight(fight_seed, start_pack_with(more), enemy, PackOrder::mixed, health);
        const Averages result = play_fight<Player>(fight, fight_seed, percent);
        way.turns += result.turns;
        way.overdrives += result.overdrives;
        way.won_percent = result.won_percent;
        way.health = result.health;
        if (fight.state().outcome != Outcome::won) {
            break;
        }
        health = std::min(fight.state().player_health + health_after_a_fight,
                          insert_beat::rules::most_health);
        if (new_cards != NewCards::none) {
            more.push_back(choose_card(new_cards, card_choice));
        }
    }
    return way;
}

template <typename Player> Row play_ways(const char* name, NewCards new_cards) {
    Row row;
    for (std::size_t kind = 0; kind < row.size(); ++kind) {
        std::vector<Averages> ways;
        ways.reserve(way_count);
        for (std::uint64_t seed = 0; seed < way_count; ++seed) {
            ways.push_back(play_way<Player>(seed, hit_percents.at(kind), new_cards));
        }
        row.at(kind) = average(ways);
    }
    print_row(name, row);
    return row;
}

} // namespace

TEST_CASE("tables: the way through the three fights with no second try") {
    print_head("The three fights");
    play_ways<CarelessPlayer>("careless, no new card", NewCards::none);
    play_ways<CarelessPlayer>("careless, any card", NewCards::random);
    const Row careless = play_ways<CarelessPlayer>("careless, best of 3", NewCards::best);
    play_ways<CarefulPlayer>("careful, no new card", NewCards::none);
    const Row any = play_ways<CarefulPlayer>("careful, any card", NewCards::random);
    const Row careful = play_ways<CarefulPlayer>("careful, best of 3", NewCards::best);
    check_that_the_beat_helps(careless);
    check_that_the_beat_helps(careful);
    // With no beat, about half of the ways of a careless player are won.
    CHECK(careless.front().won_percent > 40.0);
    CHECK(careless.front().won_percent < 75.0);
    CHECK(careless.at(1).won_percent > 80.0);
    CHECK(any.front().won_percent > 90.0);
    CHECK(careful.front().won_percent > 97.0);
}
