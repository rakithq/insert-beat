// The rules of one fight against the claw machine.
#pragma once

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/random.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace insert_beat::rules {

constexpr int most_health = 50;

enum class Outcome : std::uint8_t { open, won, lost };

// This card on the beat in a row is the overdrive.
inline constexpr int cards_for_overdrive = 4;

// All that the player can see in a fight.
struct FightState {
    int player_health = 0;
    // The damage that the next action of the enemy does not do.
    int block = 0;
    int energy = 0;
    std::vector<Card> hand;
    // The number of cards that the player can draw before the used cards are
    // mixed again.
    int cards_left = 0;
    int enemy_health = 0;
    EnemyAction next_action;
    // The card that the enemy took. It is in no pile until it comes back.
    std::optional<Card> held_card;
    // The cards on the beat in a row. The fourth one is an overdrive, and the
    // lamps start again, so there are at most 3.
    int lamps = 0;
    // The next card counts as on the beat, also when its press is not.
    bool next_on_beat = false;
    Outcome outcome = Outcome::open;
};

// What a card did.
struct PlayedCard {
    Card card;
    // It counted as on the beat, from its press or from the card before it.
    bool on_beat = false;
    bool overdrive = false;
    // The health that the enemy lost.
    int damage = 0;
};

// What the enemy did after the player ended the turn.
struct EnemyTurn {
    // The health that the player lost. 0: the block stopped all damage.
    int damage = 0;
    // The place in the new hand, before it lost the card, of the card that the
    // enemy took. Empty: the enemy took no card.
    std::optional<std::size_t> taken;
};

// The fight has no time and no screen: each call does its full step at once.
class Fight {
  public:
    // Mixes the pack and starts the first turn of the player. The same
    // seed and the same moves give the same fight on each computer.
    explicit Fight(std::uint64_t seed, std::span<const PackRow> pack = start_pack);

    // Plays the card at this place in the hand (from 0). `on_beat` tells if the
    // player pressed on the beat. Gives nothing, and changes nothing, when there
    // is no such card, when it costs more than the energy that is left, or when
    // the fight is over.
    std::optional<PlayedCard> play(std::size_t place, bool on_beat);

    // Puts the hand away, does the action of the enemy, and starts the next turn
    // of the player. Gives nothing, and changes nothing, when the fight is over.
    std::optional<EnemyTurn> end_turn();

    [[nodiscard]] const FightState& state() const noexcept { return state_; }

  private:
    void start_turn();
    // Moves cards from the draw pile to the hand.
    void draw(int cards);

    FightState state_;
    // The player draws from the end.
    std::vector<Card> draw_pile_;
    std::vector<Card> used_pile_;
    // The place of the next action in the actions of the enemy.
    std::size_t action_ = 0;
    Random random_;
};

} // namespace insert_beat::rules
