// These tests play the first fight many times. They protect one promise of the
// design: the fight is fair for a player who never hits the beat, and the beat
// makes it easier. A change of the numbers that breaks this must not go unseen.
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

using insert_beat::rules::Card;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Outcome;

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
