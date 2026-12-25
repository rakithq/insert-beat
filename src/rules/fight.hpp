// The rules of one fight.
#pragma once

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/random.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace insert_beat::rules {

constexpr int most_health = 50;

constexpr int energy_in_a_turn = 3;

// A draw stops when the hand has this number of cards.
constexpr int most_cards_in_hand = 10;

enum class Outcome : std::uint8_t { open, won, lost };

// This card on the beat in a row is the overdrive.
inline constexpr int cards_for_overdrive = 4;

constexpr std::size_t beats_in_a_bar = 4;

// Which beats of each bar count in a turn. A press near another beat is a miss.
using LitBeats = std::array<bool, beats_in_a_bar>;

// The order of the cards in the pack at the start of a fight. "written" gives the
// first card of the pack first, so a test or a picture knows the first hand.
enum class PackOrder : std::uint8_t { mixed, written };

// All that the player can see in a fight.
struct FightState {
    int player_health = 0;
    // The damage that the next action of the enemy does not do.
    int block = 0;
    // It can be more than at the start of the turn.
    int energy = 0;
    std::vector<Card> hand;
    // The number of cards that the player can draw before the used cards are
    // mixed again.
    int cards_left = 0;
    int enemy_health = 0;
    // The damage that the enemy stops until the end of this turn.
    int enemy_block = 0;
    // The damage has the one of an awake enemy in it.
    EnemyAction next_action;
    // The enemy woke up. It stays awake until the end of the fight.
    bool awake = false;
    LitBeats lit_beats{true, true, true, true};
    // The card that the enemy took. It is in no pile until it comes back.
    std::optional<Card> held_card;
    // The cards on the beat in a row. The fourth one is an overdrive, and the
    // lamps start again, so there are at most 3.
    int lamps = 0;
    // All overdrives of this fight.
    int overdrives = 0;
    // All cards of this fight that counted as on the beat.
    int cards_on_beat = 0;
    // The next card counts as on the beat, also when its press is not.
    bool next_on_beat = false;
    // A miss turns no lamp off until the end of this turn.
    bool lamps_safe = false;
    // The sum of all power cards that the player played.
    Powers powers{};
    Outcome outcome = Outcome::open;
};

// One hit of a card.
struct EnemyHit {
    // The health that the enemy lost.
    int damage = 0;
    // The damage that the block of the enemy stopped.
    int blocked = 0;
    // The enemy woke up from this hit.
    bool wakes = false;
    // It is the hit of Bass boost, and not one of the card itself.
    bool from_bass = false;
};

// What a card did.
struct PlayedCard {
    Card card;
    // It counted as on the beat, from its press or from the card before it.
    bool on_beat = false;
    bool overdrive = false;
    // The hits in their order.
    std::vector<EnemyHit> hits;
    // The health that the enemy lost with all hits.
    int damage = 0;
    // The health that the player got.
    int health = 0;
    // The enemy woke up from one of the hits.
    bool woke_up = false;
};

// One hit of the enemy.
struct PlayerHit {
    // The health that the player lost.
    int damage = 0;
    // The damage that the block of the player stopped.
    int blocked = 0;
};

// What the enemy did after the player ended the turn.
struct EnemyTurn {
    // The hits in their order. There are no more after the one that takes the last
    // health of the player.
    std::vector<PlayerHit> hits;
    // The health that the player lost with all hits.
    int damage = 0;
    // The place in the new hand, before it lost the card, of the card that the
    // enemy took. Empty: the enemy took no card.
    std::optional<std::size_t> taken;
};

// The fight has no time and no screen: each call does its full step at once.
class Fight {
  public:
    // Mixes the pack and starts the first turn of the player. The same seed and
    // the same moves give the same fight on each computer. The actions of the
    // enemy must stay at their place as long as the fight exists. `health` is the
    // health of the player at the start.
    explicit Fight(std::uint64_t seed, std::span<const PackRow> pack = start_pack,
                   const Enemy& enemy = enemies::claw_machine, PackOrder order = PackOrder::mixed,
                   int health = most_health);

    // Plays the card at this place in the hand (from 0). `on_beat` tells if the
    // player pressed on the beat. Gives nothing, and changes nothing, when there
    // is no such card, when it costs more than the energy that is left, or when
    // the fight is over.
    std::optional<PlayedCard> play(std::size_t place, bool on_beat);

    // Puts the hand away, does the action of the enemy, and starts the next turn
    // of the player. Gives nothing, and changes nothing, when the fight is over.
    std::optional<EnemyTurn> end_turn();

    [[nodiscard]] const FightState& state() const noexcept { return state_; }
    [[nodiscard]] const Enemy& enemy() const noexcept { return enemy_; }

  private:
    void start_turn();
    // The damage of an awake enemy counts for its hits, and not for its block.
    [[nodiscard]] EnemyAction find_next_action() const;
    // Lights two beats, but not the same ones as in the turn before.
    void light_two_beats();
    // After the hits of a card.
    void wake_enemy(PlayedCard& played);
    [[nodiscard]] EnemyTurn hit_player();
    // Moves cards from the draw pile to the hand. Gives the number of cards that
    // did not come, because the hand is full or no card is left.
    int draw(int cards);
    // Changes the hand for the same number of new cards and `more` cards.
    void change_hand(int more);
    // Hits the enemy one time, when it still has health.
    void hit_enemy(int damage, bool through_block, bool from_bass, PlayedCard& played);
    // `times` is how often the bonus of the card counts.
    void do_hits(int times, PlayedCard& played);
    // All that the card does after its hits.
    void do_effects(int times, PlayedCard& played);

    Enemy enemy_;
    FightState state_;
    // The player draws from the end.
    std::vector<Card> draw_pile_;
    std::vector<Card> used_pile_;
    // The place of the next action in the actions of the enemy.
    std::size_t action_ = 0;
    Random random_;
    // The beats have their own random numbers, so they do not change the cards.
    Random beat_random_;
    // The place of the lit pair in the list of all pairs. Nothing before the first
    // turn.
    std::optional<std::size_t> lit_pair_;
};

} // namespace insert_beat::rules
