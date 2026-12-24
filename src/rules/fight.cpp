#include "rules/fight.hpp"

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/random.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace insert_beat::rules {

namespace {

constexpr int cards_in_a_turn = 5;
constexpr int energy_in_a_turn = 3;
// The card on the beat that is the overdrive.
constexpr int cards_for_overdrive = 4;

// The shuffle of Fisher and Yates: each order is equally likely.
void mix(std::vector<Card>& cards, Random& random) {
    for (auto left = static_cast<std::uint32_t>(cards.size()); left > 1; --left) {
        std::swap(cards[left - 1], cards[random.below(left)]);
    }
}

} // namespace

Fight::Fight(std::uint64_t seed, std::span<const PackRow> pack) : random_(seed) {
    for (const PackRow& row : pack) {
        draw_pile_.insert(draw_pile_.end(), static_cast<std::size_t>(row.count), row.card);
    }
    mix(draw_pile_, random_);
    state_.player_health = most_health;
    state_.enemy_health = enemies::claw_machine.health;
    start_turn();
}

void Fight::start_turn() {
    state_.energy = energy_in_a_turn;
    state_.next_action = enemies::claw_machine.actions[action_];
    draw(cards_in_a_turn);
}

void Fight::draw(int cards) {
    for (int drawn = 0; drawn < cards; ++drawn) {
        if (draw_pile_.empty()) {
            std::swap(draw_pile_, used_pile_);
            mix(draw_pile_, random_);
        }
        if (draw_pile_.empty()) {
            break;
        }
        state_.hand.push_back(draw_pile_.back());
        draw_pile_.pop_back();
    }
    state_.cards_left = static_cast<int>(draw_pile_.size());
}

std::optional<PlayedCard> Fight::play(std::size_t place, bool on_beat) {
    if (state_.outcome != Outcome::open || place >= state_.hand.size() ||
        state_.hand[place].energy > state_.energy) {
        return std::nullopt;
    }
    PlayedCard played{.card = state_.hand[place]};
    const Card& card = played.card;
    state_.hand.erase(state_.hand.begin() + static_cast<std::ptrdiff_t>(place));
    state_.energy -= card.energy;

    played.on_beat = on_beat || state_.next_on_beat;
    state_.next_on_beat = card.next_on_beat;
    state_.lamps = played.on_beat ? state_.lamps + 1 : 0;
    played.overdrive = state_.lamps == cards_for_overdrive;
    if (played.overdrive) {
        state_.lamps = 0;
    }
    int times = 0;
    if (played.on_beat) {
        times = played.overdrive ? 2 : 1;
    }

    state_.block += card.block + (times * card.bonus.block);
    played.damage = std::min(card.damage + (times * card.bonus.damage), state_.enemy_health);
    state_.enemy_health -= played.damage;
    if (state_.enemy_health == 0) {
        state_.outcome = Outcome::won;
    }
    draw(times * card.bonus.cards);
    // After the draw, so that a card does not draw itself.
    used_pile_.push_back(card);
    return played;
}

std::optional<EnemyTurn> Fight::end_turn() {
    if (state_.outcome != Outcome::open) {
        return std::nullopt;
    }
    used_pile_.insert(used_pile_.end(), state_.hand.begin(), state_.hand.end());
    state_.hand.clear();

    EnemyTurn turn;
    turn.damage = std::clamp(state_.next_action.damage - state_.block, 0, state_.player_health);
    state_.player_health -= turn.damage;
    state_.block = 0;
    if (state_.player_health == 0) {
        state_.outcome = Outcome::lost;
        return turn;
    }

    const bool grab = state_.next_action.grab;
    const std::optional<Card> returned = std::exchange(state_.held_card, std::nullopt);
    action_ = (action_ + 1) % enemies::claw_machine.actions.size();
    start_turn();
    if (grab && !state_.hand.empty()) {
        turn.taken = random_.below(static_cast<std::uint32_t>(state_.hand.size()));
        const auto card = state_.hand.begin() + static_cast<std::ptrdiff_t>(*turn.taken);
        state_.held_card = *card;
        state_.hand.erase(card);
    }
    // The card comes back after the grab, so the enemy cannot take it again.
    if (returned) {
        state_.hand.push_back(*returned);
    }
    return turn;
}

} // namespace insert_beat::rules
