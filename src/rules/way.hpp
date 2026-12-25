// The way through one game: the three fights, the new card and the prize counter
// between them, and a second try after a lost fight.
#pragma once

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/random.hpp"
#include "rules/score.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace insert_beat::rules {

// What the player gets after a won fight, when another one follows.
inline constexpr int health_after_a_fight = 10;
inline constexpr int tokens_for_a_fight = 15;
// Each overdrive gives one token, up to this number.
inline constexpr int most_overdrive_tokens = 5;

// What the prize counter sells.
enum class Prize : std::uint8_t { card, health, take_out };

inline constexpr std::array<int, 3> prices{8, 6, 5};

constexpr int price_of(Prize prize) noexcept {
    return prices.at(static_cast<std::size_t>(prize));
}

inline constexpr int health_of_a_prize = 12;

// The player cannot take a card out of a pack of this size.
inline constexpr std::size_t fewest_cards = 5;

// Why the player cannot buy a prize.
enum class Obstacle : std::uint8_t { none, bought, full_health, small_pack, too_few_tokens };

// The health of an enemy at the start of a try, when the player continued this often
// in the same fight. Each time takes a tenth of its full health away, so nobody gets
// stuck. The last tenth stays.
constexpr int enemy_health_after(int full_health, int continues) noexcept {
    constexpr int parts = 10;
    return full_health * std::max(parts - continues, 1) / parts;
}

// Where the player is. After a lost fight, the player can continue.
enum class Stop : std::uint8_t { fight, new_card, prize_counter, won, lost };

// What a won fight gave.
struct Reward {
    // Less than usual when the player already had much health.
    int health = 0;
    int tokens = 0;
    // The tokens for overdrives. They are not in `tokens`.
    int overdrive_tokens = 0;
};

// Three different cards that are not in the start pack.
using CardOffer = std::array<Card, 3>;

struct WayState {
    Stop stop = Stop::fight;
    // The place of the fight in the table of all enemies. After a fight, it is still
    // the one of that fight until the player leaves the prize counter.
    std::size_t fight = 0;
    // How often the player continued in this fight.
    int continues = 0;
    // The start pack, and behind it the other cards in the order in which they came.
    std::vector<Card> pack;
    int health = most_health;
    int tokens = 0;
    // The cards after the last won fight: the free ones, and the ones of the prize
    // counter. All six are different.
    CardOffer new_cards;
    CardOffer cards_for_sale;
    // The prizes that the player bought in this visit, in the order of Prize.
    std::array<bool, prices.size()> bought{};
    // The place of the bought card in cards_for_sale.
    std::optional<std::size_t> bought_card;
    // Of the whole game until now.
    Score score;
};

// It has no screen, and it does not play the fights: make_fight gives the next one,
// and end_fight takes its result. A call that the rules do not allow now changes
// nothing, and gives false or nothing.
class Way {
  public:
    // The same seed and the same choices give the same game on each computer. The
    // first fight has the seed of the game. The offers of cards have their own random
    // numbers, so they do not change a fight.
    explicit Way(std::uint64_t seed, std::span<const PackRow> pack = start_pack,
                 PackOrder order = PackOrder::mixed);

    // The fight of this stop, from its start.
    [[nodiscard]] Fight make_fight() const;

    // Goes on after a fight that is over. After the last fight, the reward is empty,
    // because nothing comes after it.
    std::optional<Reward> end_fight(const FightState& result);

    // Goes back to the start of the lost fight: the player has the same cards and full
    // health, and the enemy has less. The cards come in another order.
    bool try_again();

    // Puts the new card at this place into the pack, and goes to the prize counter.
    bool take_new_card(std::size_t place);
    bool skip_new_card();

    // Tells if the player can buy this prize at the prize counter now.
    [[nodiscard]] Obstacle obstacle_to(Prize prize) const noexcept;
    // The tokens that the player does not have for this prize, or 0.
    [[nodiscard]] int tokens_short_of(Prize prize) const noexcept;
    bool buy_card(std::size_t place);
    bool buy_health();
    // Takes the card at this place out of the pack.
    bool take_out_card(std::size_t place);
    // Goes on to the next fight.
    bool leave_prize_counter();

    [[nodiscard]] const WayState& state() const noexcept { return state_; }

  private:
    [[nodiscard]] std::uint64_t seed_of_this_try() const;
    void offer_cards();
    // Pays the prize. Gives false when the player cannot buy it.
    bool pay(Prize prize);

    WayState state_;
    std::array<std::uint64_t, enemies::all.size()> fight_seeds_{};
    PackOrder order_;
    Random offers_;
};

} // namespace insert_beat::rules
