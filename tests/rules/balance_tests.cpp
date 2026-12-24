// These tests play fights many times. They protect the promises of the design: the
// first fight is fair for a player who never hits the beat, the beat makes it
// easier, and a new card is no trap. A change of the numbers that breaks this must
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
using insert_beat::rules::CardKind;
using insert_beat::rules::Enemy;
using insert_beat::rules::EnemyAction;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackRow;
using insert_beat::rules::Random;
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

// A player who knows all cards. It gives each card a value for this moment, and
// takes the one with the most value for its energy. A real player thinks more, so
// the numbers only compare the cards.
class SimplePlayer {
  public:
    // `percent` is how many of 100 presses are on the beat.
    explicit SimplePlayer(int percent) : chance_(static_cast<double>(percent) / 100.0) {}

    [[nodiscard]] std::optional<std::size_t> choose(const FightState& state) const {
        std::optional<std::size_t> best;
        double most = 0.0;
        for (std::size_t place = 0; place < state.hand.size(); ++place) {
            const Card& card = state.hand[place];
            if (card.energy > state.energy) {
                continue;
            }
            // A card that costs nothing is as good as one for half an energy.
            const double worth =
                value(card, state) / std::max(static_cast<double>(card.energy), 0.5);
            if (worth > most) {
                most = worth;
                best = place;
            }
        }
        return best;
    }

  private:
    // All in points of damage.
    static constexpr double health_worth = 3.0;
    static constexpr double drawn_card_worth = 2.0;
    static constexpr double energy_worth = 5.0;

    [[nodiscard]] double value(const Card& card, const FightState& state) const {
        const double beat = state.next_on_beat ? 1.0 : chance_;
        // How many turns the fight still has, more or less.
        const double turns = state.enemy_health / 12.0;
        double sum = 0.0;
        if (card.kind == CardKind::attack) {
            const double hits = card.hits + (beat * card.bonus.hits);
            const double damage = hit_damage(card, state.powers) + (beat * card.bonus.damage);
            const int stopped = card.through_block ? 0 : state.enemy_block;
            sum +=
                std::clamp((hits * damage) - stopped, 0.0, static_cast<double>(state.enemy_health));
        }
        const double open_damage = std::max(state.next_action.damage - state.block, 0);
        sum += health_worth * std::min(card.block + (beat * card.bonus.block), open_damage);
        const double lost_health = insert_beat::rules::most_health - state.player_health;
        sum += health_worth * std::min(card.health + (beat * card.bonus.health), lost_health);
        // New cards need energy to be of use.
        const bool can_go_on = state.energy > card.energy;
        const double drawn = card.cards + (beat * card.bonus.cards);
        sum += can_go_on ? drawn_card_worth * drawn : 0.0;
        sum += energy_worth * beat * card.bonus.energy;
        sum += card.next_on_beat ? 3.0 * (1.0 - chance_) : 0.0;
        sum += card.new_hand && can_go_on && state.hand.size() > 3 ? 1.0 : 0.0;
        sum += card.keeps_lamps && can_go_on && state.lamps > 1 ? 2.0 * (1.0 - chance_) : 0.0;
        // Two attacks and three cards in a turn.
        sum += turns * 2.0 * (card.powers.attack_damage + (beat * card.bonus.powers.attack_damage));
        sum += turns * 3.0 * chance_ *
               (card.powers.beat_damage + (beat * card.bonus.powers.beat_damage));
        sum += turns * health_worth / 2.0 *
               (card.powers.turn_block + (beat * card.bonus.powers.turn_block));
        return sum;
    }

    double chance_;
};

// The averages of many fights.
struct Averages {
    double won_percent = 0.0;
    double turns = 0.0;
    double health = 0.0;
    double overdrives = 0.0;
};

Averages play_fights(std::span<const PackRow> pack, const Enemy& enemy, int percent) {
    const SimplePlayer player(percent);
    Averages sum;
    for (std::uint64_t seed = 0; seed < fight_count; ++seed) {
        Fight fight(seed, pack, enemy);
        // The presses have their own numbers, so they do not change the cards.
        Random press(seed);
        // A fight that goes on for so long counts as lost.
        constexpr int most_turns = 60;
        int turns = 1;
        while (fight.state().outcome == Outcome::open && turns <= most_turns) {
            const std::optional<std::size_t> place = player.choose(fight.state());
            if (!place) {
                fight.end_turn();
                ++turns;
                continue;
            }
            const bool on_beat = press.below(100) < static_cast<std::uint32_t>(percent);
            const auto played = fight.play(*place, on_beat);
            sum.overdrives += played && played->overdrive ? 1.0 : 0.0;
        }
        sum.won_percent += fight.state().outcome == Outcome::won ? 100.0 : 0.0;
        sum.turns += turns;
        sum.health += fight.state().player_health;
    }
    return {
        .won_percent = sum.won_percent / fight_count,
        .turns = sum.turns / fight_count,
        .health = sum.health / fight_count,
        .overdrives = sum.overdrives / fight_count,
    };
}

constexpr std::array<int, 4> hit_percents{0, 40, 70, 95};

std::vector<PackRow> start_pack_with(std::span<const Card> more) {
    std::vector<PackRow> pack(insert_beat::rules::start_pack.begin(),
                              insert_beat::rules::start_pack.end());
    for (const Card& card : more) {
        pack.push_back({.card = card, .count = 1});
    }
    return pack;
}

// The result of each kind of player with this pack. Prints them in one line.
std::array<Averages, hit_percents.size()> compare(const char* name, std::span<const Card> more,
                                                  const Enemy& enemy) {
    std::array<Averages, hit_percents.size()> results;
    std::printf("| %-22s |", name);
    for (std::size_t kind = 0; kind < results.size(); ++kind) {
        const Averages result = play_fights(start_pack_with(more), enemy, hit_percents.at(kind));
        results.at(kind) = result;
        std::printf(" %3.0f%% %4.1f %4.1f %3.1f |", result.won_percent, result.turns, result.health,
                    result.overdrives);
    }
    std::printf("\n");
    return results;
}

// This enemy is only for the tables. It has a long fight with much damage and some
// block, so it shows what the first fight is too short for.
constexpr std::array<EnemyAction, 4> long_fight_actions{
    {{.damage = 13}, {.damage = 8, .block = 8}, {.damage = 17}, {.damage = 11}},
};
constexpr Enemy long_fight{.health = 100, .actions = long_fight_actions};

void print_head(const char* enemy) {
    std::printf("\n%s. In each box: fights won, turns, health left, overdrives.\n", enemy);
    std::printf("| %-22s |", "Pack");
    for (const int percent : hit_percents) {
        std::printf(" %2d%% on the beat      |", percent);
    }
    std::printf("\n");
}

} // namespace

TEST_CASE("tables: the first fight stays fair with each new card") {
    print_head("Claw machine");
    const auto start = compare("start pack", {}, enemies::claw_machine);
    CHECK(start.front().won_percent == 100.0);
    for (std::size_t kind = 1; kind < start.size(); ++kind) {
        CHECK(start.at(kind).won_percent == 100.0);
        CHECK(start.at(kind).turns < start.at(kind - 1).turns);
        CHECK(start.at(kind).health > start.at(kind - 1).health);
    }
    for (const Card& card : cards::all) {
        if (std::ranges::any_of(insert_beat::rules::start_pack, [&](const PackRow& row) {
                return std::string_view(row.card.id) == card.id;
            })) {
            continue;
        }
        const auto results = compare(card.id, std::array{card}, enemies::claw_machine);
        CHECK(results.front().won_percent == 100.0);
        // One more card makes the good ones of the pack a little rarer.
        CHECK(results.front().health > start.front().health - 2.0);
    }
}

TEST_CASE("tables: packs with new cards, and a long fight") {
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
    for (const Enemy& enemy : {enemies::claw_machine, long_fight}) {
        print_head(enemy.health == long_fight.health ? "A long fight" : "Claw machine");
        compare("start pack", {}, enemy);
        for (const Pack& pack : packs) {
            compare(pack.name, pack.more, enemy);
        }
    }
    std::printf("\n");
    for (const Card& card : cards::all) {
        compare(card.id, std::array{card}, long_fight);
    }
}
