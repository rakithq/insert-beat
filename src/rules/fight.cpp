#include "rules/fight.hpp"

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/random.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace insert_beat::rules {

namespace {

constexpr int cards_in_a_turn = 5;

constexpr std::uint64_t sequence_of_beats = 1;

constexpr std::array<LitBeats, 6> pairs_of_beats{
    {
        {true, true, false, false},
        {true, false, true, false},
        {true, false, false, true},
        {false, true, true, false},
        {false, true, false, true},
        {false, false, true, true},
    },
};

// The shuffle of Fisher and Yates: each order is equally likely.
void mix(std::vector<Card>& cards, Random& random) {
    for (auto left = static_cast<std::uint32_t>(cards.size()); left > 1; --left) {
        std::swap(cards[left - 1], cards[random.below(left)]);
    }
}

} // namespace

Fight::Fight(std::uint64_t seed, std::span<const PackRow> pack, const Enemy& enemy, PackOrder order,
             int health)
    : enemy_(enemy), random_(seed), beat_random_(seed, sequence_of_beats) {
    for (const PackRow& row : pack) {
        draw_pile_.insert(draw_pile_.end(), static_cast<std::size_t>(row.count), row.card);
    }
    if (order == PackOrder::mixed) {
        mix(draw_pile_, random_);
    } else {
        std::ranges::reverse(draw_pile_);
    }
    state_.player_health = health;
    state_.enemy_health = enemy_.health;
    start_turn();
}

void Fight::start_turn() {
    state_.energy = energy_in_a_turn;
    state_.block = state_.powers.turn_block;
    state_.lamps_safe = false;
    state_.next_action = find_next_action();
    if (enemy_.lights_two_beats) {
        light_two_beats();
    }
    draw(cards_in_a_turn);
}

EnemyAction Fight::find_next_action() const {
    EnemyAction action = enemy_.actions[action_];
    if (state_.awake && action.damage > 0) {
        action.damage += enemy_.awake_damage;
    }
    return action;
}

void Fight::light_two_beats() {
    const std::size_t others = pairs_of_beats.size() - (lit_pair_ ? 1 : 0);
    std::size_t pair = beat_random_.below(static_cast<std::uint32_t>(others));
    if (lit_pair_ && pair >= *lit_pair_) {
        ++pair;
    }
    lit_pair_ = pair;
    state_.lit_beats = pairs_of_beats.at(pair);
}

int Fight::draw(int cards) {
    int left = cards;
    while (left > 0 && state_.hand.size() < most_cards_in_hand) {
        if (draw_pile_.empty()) {
            std::swap(draw_pile_, used_pile_);
            mix(draw_pile_, random_);
        }
        if (draw_pile_.empty()) {
            break;
        }
        state_.hand.push_back(draw_pile_.back());
        draw_pile_.pop_back();
        --left;
    }
    state_.cards_left = static_cast<int>(draw_pile_.size());
    return left;
}

void Fight::change_hand(int more) {
    const std::vector<Card> old_hand = std::exchange(state_.hand, {});
    const int missing = draw(static_cast<int>(old_hand.size()) + more);
    // Only now, so that all other cards come before the ones of the old hand.
    used_pile_.insert(used_pile_.end(), old_hand.begin(), old_hand.end());
    draw(missing);
}

void Fight::hit_enemy(int damage, bool through_block, bool from_bass, PlayedCard& played) {
    if (state_.enemy_health == 0) {
        return;
    }
    const int blocked = through_block ? 0 : std::min(damage, state_.enemy_block);
    const int lost = std::min(damage - blocked, state_.enemy_health);
    state_.enemy_block -= blocked;
    state_.enemy_health -= lost;
    played.damage += lost;
    played.hits.push_back({.damage = lost, .blocked = blocked, .from_bass = from_bass});
}

void Fight::wake_enemy(PlayedCard& played) {
    const int half = enemy_.health / 2;
    if (enemy_.awake_damage == 0 || state_.awake || state_.enemy_health > half) {
        return;
    }
    state_.awake = true;
    state_.next_action = find_next_action();
    played.woke_up = true;
    // From the last hit back to the one that took the health to the half.
    int before = state_.enemy_health;
    for (EnemyHit& hit : std::views::reverse(played.hits)) {
        before += hit.damage;
        if (before > half) {
            hit.wakes = true;
            return;
        }
    }
}

void Fight::do_hits(int times, PlayedCard& played) {
    const Card& card = played.card;
    if (card.kind == CardKind::attack) {
        const int damage = hit_damage(card, state_.powers) + (times * card.bonus.damage);
        const int hits = card.hits + (times * card.bonus.hits);
        for (int hit = 0; hit < hits; ++hit) {
            hit_enemy(damage, card.through_block, false, played);
        }
    }
    if (played.on_beat && state_.powers.beat_damage > 0) {
        hit_enemy(state_.powers.beat_damage, false, true, played);
    }
}

void Fight::do_effects(int times, PlayedCard& played) {
    const Card& card = played.card;
    const Bonus& bonus = card.bonus;
    state_.block += card.block + (times * bonus.block);
    state_.energy += times * bonus.energy;
    played.health =
        std::min(card.health + (times * bonus.health), most_health - state_.player_health);
    state_.player_health += played.health;
    Powers& powers = state_.powers;
    powers.attack_damage += card.powers.attack_damage + (times * bonus.powers.attack_damage);
    powers.beat_damage += card.powers.beat_damage + (times * bonus.powers.beat_damage);
    powers.turn_block += card.powers.turn_block + (times * bonus.powers.turn_block);
    const int cards = card.cards + (times * bonus.cards);
    if (card.new_hand) {
        change_hand(cards);
    } else {
        draw(cards);
    }
}

std::optional<PlayedCard> Fight::play(std::size_t place, bool on_beat) {
    if (state_.outcome != Outcome::open || place >= state_.hand.size() ||
        state_.hand[place].energy > state_.energy) {
        return std::nullopt;
    }
    PlayedCard played;
    played.card = state_.hand[place];
    const Card& card = played.card;
    state_.hand.erase(state_.hand.begin() + static_cast<std::ptrdiff_t>(place));
    state_.energy -= card.energy;

    played.on_beat = on_beat || state_.next_on_beat;
    state_.next_on_beat = card.next_on_beat;
    // Before the lamps, because the card protects its own miss too.
    state_.lamps_safe = state_.lamps_safe || card.keeps_lamps;
    if (played.on_beat) {
        ++state_.cards_on_beat;
        ++state_.lamps;
    } else if (!state_.lamps_safe) {
        state_.lamps = 0;
    }
    played.overdrive = state_.lamps == cards_for_overdrive;
    if (played.overdrive) {
        state_.lamps = 0;
        ++state_.overdrives;
    }
    int times = 0;
    if (played.on_beat) {
        times = played.overdrive ? 2 : 1;
    }

    do_hits(times, played);
    if (state_.enemy_health == 0) {
        state_.outcome = Outcome::won;
        return played;
    }
    wake_enemy(played);
    do_effects(times, played);
    // After the draw, so that a card does not draw itself.
    if (!card.once) {
        used_pile_.push_back(card);
    }
    return played;
}

EnemyTurn Fight::hit_player() {
    EnemyTurn turn;
    const EnemyAction& action = state_.next_action;
    for (int hit = 0; action.damage > 0 && hit < action.hits && state_.player_health > 0; ++hit) {
        const int blocked = std::min(action.damage, state_.block);
        const int lost = std::min(action.damage - blocked, state_.player_health);
        state_.block -= blocked;
        state_.player_health -= lost;
        turn.damage += lost;
        turn.hits.push_back({.damage = lost, .blocked = blocked});
    }
    state_.block = 0;
    return turn;
}

std::optional<EnemyTurn> Fight::end_turn() {
    if (state_.outcome != Outcome::open) {
        return std::nullopt;
    }
    used_pile_.insert(used_pile_.end(), state_.hand.begin(), state_.hand.end());
    state_.hand.clear();

    EnemyTurn turn = hit_player();
    // The block of the action before this one is gone.
    state_.enemy_block = state_.next_action.block;
    if (state_.player_health == 0) {
        state_.outcome = Outcome::lost;
        return turn;
    }

    const bool grab = state_.next_action.grab;
    const std::optional<Card> returned = std::exchange(state_.held_card, std::nullopt);
    action_ = (action_ + 1) % enemy_.actions.size();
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
