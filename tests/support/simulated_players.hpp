// Two kinds of players for the tests of the balance, and what both do between the
// fights. They know all cards. A real player is somewhere between them.
#pragma once

#include "rules/cards.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace insert_beat::test {

// Looks at one card at a time, takes the one that does the most for its energy, and
// cares more about damage than about the own health.
class CarelessPlayer {
  public:
    // `chance` tells which part of the presses is on the beat, from 0 to 1.
    explicit CarelessPlayer(double chance) : chance_(chance) {}

    // The place of the next card in the hand, or nothing to end the turn.
    [[nodiscard]] std::optional<std::size_t> choose(const rules::FightState& state) const {
        std::optional<std::size_t> best;
        double most = 0.0;
        for (std::size_t place = 0; place < state.hand.size(); ++place) {
            const rules::Card& card = state.hand[place];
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
    static constexpr double health_worth = 1.1;
    static constexpr double drawn_card_worth = 2.0;
    static constexpr double energy_worth = 5.0;

    [[nodiscard]] double value(const rules::Card& card, const rules::FightState& state) const {
        const double beat = state.next_on_beat ? 1.0 : chance_;
        double sum = 0.0;
        if (card.kind == rules::CardKind::attack) {
            const double hits = card.hits + (beat * card.bonus.hits);
            const double damage =
                rules::hit_damage(card, state.powers) + (beat * card.bonus.damage);
            const int stopped = card.through_block ? 0 : state.enemy_block;
            sum +=
                std::clamp((hits * damage) - stopped, 0.0, static_cast<double>(state.enemy_health));
        }
        const double open_damage =
            std::max((state.next_action.damage * state.next_action.hits) - state.block, 0);
        sum += health_worth * std::min(card.block + (beat * card.bonus.block), open_damage);
        const double lost_health = rules::most_health - state.player_health;
        sum += health_worth * std::min(card.health + (beat * card.bonus.health), lost_health);
        return sum + rhythm_value(card, state, beat) + power_value(card, state, beat);
    }

    [[nodiscard]] double rhythm_value(const rules::Card& card, const rules::FightState& state,
                                      double beat) const {
        // New cards need energy to be of use.
        const bool can_go_on = state.energy > card.energy;
        const double drawn = card.cards + (beat * card.bonus.cards);
        double sum = can_go_on ? drawn_card_worth * drawn : 0.0;
        sum += energy_worth * beat * card.bonus.energy;
        sum += card.next_on_beat ? 3.0 * (1.0 - chance_) : 0.0;
        sum += card.new_hand && can_go_on && state.hand.size() > 3 ? 1.0 : 0.0;
        sum += card.keeps_lamps && can_go_on && state.lamps > 1 ? 2.0 * (1.0 - chance_) : 0.0;
        return sum;
    }

    [[nodiscard]] double power_value(const rules::Card& card, const rules::FightState& state,
                                     double beat) const {
        // How many turns the fight still has, more or less.
        const double turns = state.enemy_health / 12.0;
        const rules::Powers& bonus = card.bonus.powers;
        // Two attacks and three cards in a turn.
        double sum = turns * 2.0 * (card.powers.attack_damage + (beat * bonus.attack_damage));
        sum += turns * 3.0 * chance_ * (card.powers.beat_damage + (beat * bonus.beat_damage));
        sum += turns * health_worth * (card.powers.turn_block + (beat * bonus.turn_block));
        return sum;
    }

    double chance_;
};

// Compares all ways to play the hand, sees what the enemy does next, and cares more
// about the own health than about damage. It counts with the averages of its presses,
// and it does not know which cards it will draw.
class CarefulPlayer {
  public:
    explicit CarefulPlayer(double chance) : chance_(chance) {}

    [[nodiscard]] std::optional<std::size_t> choose(const rules::FightState& state) const {
        std::optional<std::size_t> best;
        std::optional<double> most;
        std::vector<Plan> open{start(state)};
        while (!open.empty()) {
            const Plan plan = open.back();
            open.pop_back();
            // With the same result, the shorter plan is better.
            const double worth = value(plan, state) - (0.01 * plan.cards);
            if (!most || worth > *most + 1e-6) {
                most = worth;
                best = plan.first;
            }
            if (plan.enemy_health > 0.0 && plan.cards < most_cards) {
                add_next_cards(plan, state, open);
            }
        }
        return best;
    }

  private:
    // A longer plan is almost never better, and it needs much more time.
    static constexpr int most_cards = 6;
    // All in points of damage.
    static constexpr double health_worth = 2.2;
    static constexpr double drawn_card_worth = 5.0;
    static constexpr double lamp_worth = 1.0;
    static constexpr double overdrive_worth = 4.0;
    static constexpr double win_worth = 1000.0;
    static constexpr double loss_worth = -500.0;

    // A part of the turn, with the averages of all values.
    struct Plan {
        std::optional<std::size_t> first;
        int cards = 0;
        std::bitset<rules::most_cards_in_hand> used;
        double energy = 0.0;
        double health = 0.0;
        double block = 0.0;
        double enemy_health = 0.0;
        double enemy_block = 0.0;
        double attack_damage = 0.0;
        double beat_damage = 0.0;
        double turn_block = 0.0;
        double drawn = 0.0;
        double lamps = 0.0;
        double overdrives = 0.0;
        bool next_on_beat = false;
        bool lamps_safe = false;
    };

    [[nodiscard]] static Plan start(const rules::FightState& state) {
        return {
            .first = std::nullopt,
            .cards = 0,
            .used = {},
            .energy = static_cast<double>(state.energy),
            .health = static_cast<double>(state.player_health),
            .block = static_cast<double>(state.block),
            .enemy_health = static_cast<double>(state.enemy_health),
            .enemy_block = static_cast<double>(state.enemy_block),
            .attack_damage = static_cast<double>(state.powers.attack_damage),
            .beat_damage = static_cast<double>(state.powers.beat_damage),
            .turn_block = static_cast<double>(state.powers.turn_block),
            .drawn = 0.0,
            .lamps = static_cast<double>(state.lamps),
            .overdrives = 0.0,
            .next_on_beat = state.next_on_beat,
            .lamps_safe = state.lamps_safe,
        };
    }

    [[nodiscard]] double value(const Plan& plan, const rules::FightState& state) const {
        if (plan.enemy_health <= 0.0) {
            return win_worth + plan.health;
        }
        const rules::EnemyAction& action = state.next_action;
        const double health =
            plan.health - std::max((action.damage * action.hits) - plan.block, 0.0);
        const double turns = state.enemy_health / 12.0;
        double sum = state.enemy_health - plan.enemy_health;
        sum += (health_worth * health) + (health <= 0.0 ? loss_worth : 0.0);
        sum += (lamp_worth * plan.lamps) + (overdrive_worth * plan.overdrives);
        sum += turns * 2.0 * plan.attack_damage;
        sum += turns * 3.0 * chance_ * plan.beat_damage;
        sum += turns * 0.6 * health_worth * plan.turn_block;
        // A new card needs energy to be of use.
        sum += drawn_card_worth * std::min(plan.drawn, plan.energy);
        return sum;
    }

    void add_next_cards(const Plan& plan, const rules::FightState& state,
                        std::vector<Plan>& open) const {
        for (std::size_t place = 0; place < state.hand.size(); ++place) {
            const rules::Card& card = state.hand[place];
            if (plan.used.test(place) || card.energy > plan.energy + 1e-6 ||
                is_seen(plan, state, place)) {
                continue;
            }
            Plan next = after(plan, card);
            next.first = plan.first ? plan.first : place;
            next.used.set(place);
            if (card.new_hand) {
                next.drawn += static_cast<double>(state.hand.size() - next.used.count());
                next.used.set();
            }
            open.push_back(next);
        }
    }

    // Two equal cards give the same plan, so only the first one counts.
    [[nodiscard]] static bool is_seen(const Plan& plan, const rules::FightState& state,
                                      std::size_t place) {
        for (std::size_t other = 0; other < place; ++other) {
            if (!plan.used.test(other) &&
                std::string_view(state.hand[other].id) == state.hand[place].id) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] Plan after(const Plan& plan, const rules::Card& card) const {
        const double beat = plan.next_on_beat ? 1.0 : chance_;
        const rules::Bonus& bonus = card.bonus;
        Plan next = plan;
        ++next.cards;
        next.next_on_beat = card.next_on_beat;
        light_lamps(next, card, beat);
        if (card.kind == rules::CardKind::attack) {
            const double damage = card.damage + plan.attack_damage + (beat * bonus.damage);
            hit(next, (card.hits + (beat * bonus.hits)) * damage, card.through_block);
        }
        hit(next, beat * plan.beat_damage, false);
        next.energy += (beat * bonus.energy) - card.energy;
        next.block += card.block + (beat * bonus.block);
        next.health = std::min(next.health + card.health + (beat * bonus.health),
                               static_cast<double>(rules::most_health));
        next.drawn += card.cards + (beat * bonus.cards);
        next.attack_damage += card.powers.attack_damage + (beat * bonus.powers.attack_damage);
        next.beat_damage += card.powers.beat_damage + (beat * bonus.powers.beat_damage);
        next.turn_block += card.powers.turn_block + (beat * bonus.powers.turn_block);
        return next;
    }

    static void light_lamps(Plan& plan, const rules::Card& card, double beat) {
        plan.lamps_safe = plan.lamps_safe || card.keeps_lamps;
        const bool full = plan.lamps > rules::cards_for_overdrive - 1.1;
        const double after_hit = full ? 0.0 : plan.lamps + 1.0;
        const double after_miss = plan.lamps_safe ? plan.lamps : 0.0;
        plan.overdrives += full ? beat : 0.0;
        plan.lamps = (beat * after_hit) + ((1.0 - beat) * after_miss);
    }

    static void hit(Plan& plan, double damage, bool through_block) {
        const double stopped = through_block ? 0.0 : std::min(plan.enemy_block, damage);
        plan.enemy_block -= stopped;
        plan.enemy_health -= damage - stopped;
    }

    double chance_;
};

// The new cards from the best to the worst for a player with no beat, as the tables
// of the balance show them.
inline constexpr std::array<std::string_view, 17> best_cards{
    "neon_glow",  "tilt_guard", "screen_saver",  "side_step",  "high_score",    "extra_life",
    "token_toss", "double_tap", "final_round",   "heavy_kick", "laser",         "button_mash",
    "remix",      "drum_fill",  "combo_starter", "bass_boost", "hold_the_note",
};

inline std::size_t best_place(const rules::CardOffer& offer) {
    const auto best = std::ranges::min_element(offer, {}, [](const rules::Card& card) {
        return std::ranges::find(best_cards, card.id) - best_cards.begin();
    });
    return static_cast<std::size_t>(best - offer.begin());
}

// Uses the prize counter in a sensible way: first health when it is low, then a good
// card, and with the other tokens a Quick jab less, because the new cards are better.
inline void visit_prize_counter(rules::Way& way) {
    // With this health or less, the player can use all of the health that the counter
    // sells.
    constexpr int low_health = rules::most_health - rules::health_of_a_prize;
    if (way.state().health <= low_health) {
        way.buy_health();
    }
    way.buy_card(best_place(way.state().cards_for_sale));
    const auto jab = std::ranges::find(way.state().pack, std::string_view("quick_jab"),
                                       [](const rules::Card& card) { return card.id; });
    way.take_out_card(static_cast<std::size_t>(jab - way.state().pack.begin()));
    way.buy_health();
}

} // namespace insert_beat::test
