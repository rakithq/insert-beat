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
#include "rules/score.hpp"
#include "rules/way.hpp"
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
using insert_beat::rules::PackRow;
using insert_beat::rules::Random;
using insert_beat::rules::ScorePart;
using insert_beat::rules::Stop;
using insert_beat::rules::Way;
using insert_beat::test::best_cards;
using insert_beat::test::best_place;
using insert_beat::test::CarefulPlayer;
using insert_beat::test::CarelessPlayer;
using insert_beat::test::visit_prize_counter;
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
constexpr double health_of_chance = 0.0;
#else
constexpr std::uint64_t table_fight_count = 40;
constexpr std::uint64_t way_count = 100;
// With so few fights, a few unlucky ones are a large part.
constexpr double percent_of_chance = 10.0;
constexpr double health_of_chance = 4.0;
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

// The least fights of 100 that a careful player must win. The player has full health
// and only one new card, so in a real game the last fight is easier than here.
struct LeastWon {
    double start_pack_with_no_beat = 0.0;
    double with_no_beat = 0.0;
    double with_the_beat = 0.0;
};

void check_each_new_card(const Enemy& enemy, const LeastWon& least) {
    print_head(enemy.id);
    const Row start = play_enemy("start pack", {}, enemy);
    check_that_the_beat_helps(start);
    CHECK(start.front().won_percent >= least.start_pack_with_no_beat - percent_of_chance);
    for (const Card& card : cards::all) {
        const Row row = play_enemy(card.id, std::array{card}, enemy);
        CHECK(row.front().won_percent >= least.with_no_beat - percent_of_chance);
        for (std::size_t kind = 1; kind < row.size(); ++kind) {
            CHECK(row.at(kind).won_percent >= least.with_the_beat - percent_of_chance);
            // One more card makes the good ones of the pack a little rarer.
            CHECK(row.at(kind).health > start.at(kind).health - 5.0 - health_of_chance);
        }
    }
}

} // namespace

TEST_CASE("tables: the claw machine stays fair with each new card") {
    check_each_new_card(
        enemies::claw_machine,
        {.start_pack_with_no_beat = 100.0, .with_no_beat = 100.0, .with_the_beat = 99.0});
}

TEST_CASE("tables: the dance machine stays fair with each new card") {
    check_each_new_card(
        enemies::dance_machine,
        {.start_pack_with_no_beat = 99.0, .with_no_beat = 99.0, .with_the_beat = 99.0});
}

// Nobody comes to the oldest machine with one new card only. The test of whole games
// shows if a card is a trap.
TEST_CASE("tables: the oldest machine stays fair with each new card") {
    check_each_new_card(
        enemies::oldest_machine,
        {.start_pack_with_no_beat = 60.0, .with_no_beat = 25.0, .with_the_beat = 88.0});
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
            const bool last = std::string_view(enemy.id) == enemies::oldest_machine.id;
            CHECK(row.front().won_percent >= (last ? 15.0 : 99.0) - percent_of_chance);
            CHECK(row.at(1).won_percent >= (last ? 82.0 : 99.0) - percent_of_chance);
        }
    }
}

namespace {

enum class Between : std::uint8_t {
    nothing,
    // One of the three new cards, and nothing from the prize counter.
    any_card,
    best_card,
    // The best new card and the prize counter.
    prize_counter,
};

void go_to_next_fight(Way& way, Between between, Random& any) {
    switch (between) {
    case Between::nothing:
        way.skip_new_card();
        break;
    case Between::any_card:
        way.take_new_card(any.below(3));
        break;
    case Between::best_card:
        way.take_new_card(best_place(way.state().new_cards));
        break;
    case Between::prize_counter:
        way.take_new_card(best_place(way.state().new_cards));
        visit_prize_counter(way);
        break;
    }
    way.leave_prize_counter();
}

struct WayRow {
    Row row;
    // How many games each fight ended, for each kind of presses.
    std::array<std::array<double, enemies::all.size()>, hit_percents.size()> lost{};
};

// One game with no second try. Gives its values, and counts the fight that was lost.
template <typename Player>
Averages play_way(std::uint64_t seed, int percent, Between between,
                  std::array<double, enemies::all.size()>& lost,
                  std::span<const PackRow> pack = insert_beat::rules::start_pack) {
    Way way(seed, pack);
    Random any(seed);
    Averages game;
    while (way.state().stop == Stop::fight) {
        const std::size_t place = way.state().fight;
        Fight fight = way.make_fight();
        const Averages result =
            play_fight<Player>(fight, (seed * enemies::all.size()) + place, percent);
        game.turns += result.turns;
        game.overdrives += result.overdrives;
        game.won_percent = result.won_percent;
        game.health = result.health;
        if (fight.state().outcome != Outcome::won) {
            lost.at(place) += 1.0;
            break;
        }
        way.end_fight(fight.state());
        go_to_next_fight(way, between, any);
    }
    return game;
}

template <typename Player>
WayRow play_ways(const char* name, Between between, std::uint64_t game_count) {
    WayRow result;
    for (std::size_t kind = 0; kind < result.row.size(); ++kind) {
        std::vector<Averages> ways;
        ways.reserve(game_count);
        for (std::uint64_t seed = 0; seed < game_count; ++seed) {
            ways.push_back(
                play_way<Player>(seed, hit_percents.at(kind), between, result.lost.at(kind)));
        }
        result.row.at(kind) = average(ways);
    }
    print_row(name, result.row);
    const double part = 100.0 / static_cast<double>(game_count);
    std::printf("| %-22s |", "  lost in fight 1 2 3");
    for (const auto& lost : result.lost) {
        std::printf(" %5.1f%% %5.1f%% %5.1f%% |", part * lost.at(0), part * lost.at(1),
                    part * lost.at(2));
    }
    std::printf("\n");
    return result;
}

} // namespace

TEST_CASE("tables: the way through the three fights with no prize counter") {
    // It is only here to compare.
    constexpr std::uint64_t count = way_count / 2;
    print_head("The three fights, no prize counter");
    play_ways<CarelessPlayer>("careless, no new card", Between::nothing, count);
    play_ways<CarelessPlayer>("careless, any card", Between::any_card, count);
    const Row careless =
        play_ways<CarelessPlayer>("careless, best of 3", Between::best_card, count).row;
    play_ways<CarefulPlayer>("careful, no new card", Between::nothing, count);
    play_ways<CarefulPlayer>("careful, any card", Between::any_card, count);
    const Row careful =
        play_ways<CarefulPlayer>("careful, best of 3", Between::best_card, count).row;
    check_that_the_beat_helps(careless);
    check_that_the_beat_helps(careful);
}

TEST_CASE("tables: a game with the prize counter and no second try") {
    print_head("A game with the prize counter");
    const WayRow careless =
        play_ways<CarelessPlayer>("careless", Between::prize_counter, way_count);
    const WayRow careful = play_ways<CarefulPlayer>("careful", Between::prize_counter, way_count);
    for (const WayRow* const player : {&careless, &careful}) {
        check_that_the_beat_helps(player->row);
        // The claw machine teaches the game.
        CHECK(player->lost.front().front() == 0.0);
        CHECK(player->row.at(1).won_percent > 80.0 - percent_of_chance);
    }
    // With no beat, about half of the games of a careless player are won, and a careful
    // player must take care too.
    const double careless_won = careless.row.front().won_percent;
    CHECK(careless_won >= 45.0 - percent_of_chance);
    CHECK(careless_won <= 65.0 + percent_of_chance);
    CHECK(careful.row.front().won_percent >= 85.0);
    CHECK(careful.row.front().won_percent < 99.0);
    CHECK(careful.row.at(1).won_percent > 98.0 - percent_of_chance);
}

// Each card is in the pack from the first fight on, as after a bad choice. The player
// then goes on in a sensible way.
TEST_CASE("tables: no new card is a trap in a whole game") {
    constexpr std::uint64_t game_count = way_count / 5;
    std::printf("\nA careful player who has this card too. Won with 0%% and 40%% on the beat.\n");
    for (const std::string_view id : best_cards) {
        const std::optional<Card> card = cards::find(id);
        REQUIRE(card.has_value());
        const std::vector<PackRow> pack = start_pack_with(std::array{*card});
        std::array<double, 2> won{};
        for (std::size_t kind = 0; kind < won.size(); ++kind) {
            std::array<double, enemies::all.size()> lost{};
            for (std::uint64_t seed = 0; seed < game_count; ++seed) {
                const Averages game = play_way<CarefulPlayer>(seed, hit_percents.at(kind),
                                                              Between::prize_counter, lost, pack);
                won.at(kind) += game.won_percent / static_cast<double>(game_count);
            }
        }
        std::printf("| %-22s | %5.1f%% | %5.1f%% |\n", card->id, won.front(), won.back());
        CHECK(won.front() >= 80.0 - (2.0 * percent_of_chance));
        CHECK(won.back() >= 95.0 - (2.0 * percent_of_chance));
    }
}

// Whole games in which the player always continues after a lost fight.

namespace {

// Always plays the first card that it can pay, as a player who only presses Enter.
class FirstCardPlayer {
  public:
    explicit FirstCardPlayer(double /*chance*/) {}

    [[nodiscard]] static std::optional<std::size_t> choose(const FightState& state) {
        return first_choice(state);
    }
};

// The averages of many games of one kind of player.
struct Continued {
    // Games that reach the end screen, and the ones of them with no lost fight.
    double ended_percent = 0.0;
    double at_once_percent = 0.0;
    double continues = 0.0;
    double score = 0.0;
    // The highest number in one game, and in one fight.
    int most_continues = 0;
    int most_in_a_fight = 0;
};

// One game. Gives true when the player reaches the end.
template <typename Player>
bool play_to_the_end(Way& way, std::uint64_t seed, int percent, Between between, Continued& sum) {
    // With 10% of the health of an enemy, nobody needs so many fights.
    constexpr int most_fights = 100;
    Random any(seed);
    for (int fights = 0; fights < most_fights; ++fights) {
        Fight fight = way.make_fight();
        // The first try is the same as in a game with no second one.
        const auto continues = static_cast<std::uint64_t>(way.state().continues);
        const std::uint64_t press_seed = (seed * enemies::all.size()) + way.state().fight;
        play_fight<Player>(fight, press_seed + (continues << 32U), percent);
        if (!way.end_fight(fight.state())) {
            // It goes on and on.
            return false;
        }
        if (way.state().stop == Stop::won) {
            return true;
        }
        if (way.try_again()) {
            sum.most_in_a_fight = std::max(sum.most_in_a_fight, way.state().continues);
        } else {
            go_to_next_fight(way, between, any);
        }
    }
    return false;
}

template <typename Player>
std::array<Continued, hit_percents.size()> play_with_continue(const char* name, Between between) {
    std::array<Continued, hit_percents.size()> row;
    const double part = 100.0 / static_cast<double>(way_count);
    for (std::size_t kind = 0; kind < row.size(); ++kind) {
        Continued& result = row.at(kind);
        for (std::uint64_t seed = 0; seed < way_count; ++seed) {
            Way way(seed);
            const bool ended =
                play_to_the_end<Player>(way, seed, hit_percents.at(kind), between, result);
            const int continues = way.state().score.count(ScorePart::continues);
            result.ended_percent += ended ? part : 0.0;
            result.at_once_percent += ended && continues == 0 ? part : 0.0;
            result.continues += continues * part / 100.0;
            result.score += way.state().score.total() * part / 100.0;
            result.most_continues = std::max(result.most_continues, continues);
        }
    }
    std::printf("| %-26s |", name);
    for (const Continued& result : row) {
        std::printf(" %5.1f%% %5.1f%% %4.2f %2d (%d) %4.0f |", result.ended_percent,
                    result.at_once_percent, result.continues, result.most_continues,
                    result.most_in_a_fight, result.score);
    }
    std::printf("\n");
    return row;
}

} // namespace

TEST_CASE("tables: with \"Continue?\", each game reaches the end") {
    std::printf("\nWhole games with \"Continue?\". In each box: reached the end, with no lost "
                "fight, continues, most in a game (in a fight), score.\n| %-26s |",
                "Player");
    for (const int percent : hit_percents) {
        std::printf(" %2d%% on the beat                  |", percent);
    }
    std::printf("\n");
    const auto careful = play_with_continue<CarefulPlayer>("careful", Between::prize_counter);
    const auto careless = play_with_continue<CarelessPlayer>("careless", Between::prize_counter);
    const std::array weak{
        play_with_continue<CarelessPlayer>("careless, no prize counter", Between::best_card),
        play_with_continue<CarelessPlayer>("careless, no new card", Between::nothing),
        play_with_continue<FirstCardPlayer>("first card", Between::prize_counter),
        play_with_continue<FirstCardPlayer>("first card, no new card", Between::nothing),
    };
    const auto check_end = [](const auto& row) {
        for (const Continued& result : row) {
            CHECK(result.ended_percent > 99.999);
        }
        // The beat helps here too.
        for (std::size_t kind = 1; kind < row.size(); ++kind) {
            CHECK(row.at(kind).score > row.at(kind - 1).score);
            CHECK(row.at(kind).continues <= row.at(kind - 1).continues);
        }
    };
    check_end(careful);
    check_end(careless);
    std::ranges::for_each(weak, check_end);
    // Care gives more points than a second try.
    for (std::size_t kind = 0; kind < careful.size(); ++kind) {
        CHECK(careful.at(kind).score > careless.at(kind).score);
    }
}
