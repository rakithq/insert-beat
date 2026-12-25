#include "rules/way.hpp"

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/random.hpp"
#include "rules/score.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace insert_beat::rules {

namespace {

// The dance machine has the sequence 1 for its beats.
constexpr std::uint64_t sequence_of_offers = 2;
constexpr std::uint64_t sequence_of_seeds = 3;
// The seeds of the second try of each fight, and the sequence after it has the ones
// of the third try.
constexpr std::uint64_t first_sequence_of_tries = 4;

std::uint64_t next_seed(Random& random) {
    constexpr unsigned half = 32;
    const std::uint64_t high = random.next();
    return (high << half) | random.next();
}

bool is_in_start_pack(const Card& card) {
    return std::ranges::any_of(
        start_pack, [&](const PackRow& row) { return std::string_view(row.card.id) == card.id; });
}

} // namespace

Way::Way(std::uint64_t seed, std::span<const PackRow> pack, PackOrder order)
    : order_(order), offers_(seed, sequence_of_offers) {
    for (const PackRow& row : pack) {
        state_.pack.insert(state_.pack.end(), static_cast<std::size_t>(row.count), row.card);
    }
    Random seeds(seed, sequence_of_seeds);
    std::ranges::generate(fight_seeds_, [&] { return next_seed(seeds); });
    fight_seeds_.front() = seed;
}

Fight Way::make_fight() const {
    std::vector<PackRow> rows;
    rows.reserve(state_.pack.size());
    for (const Card& card : state_.pack) {
        rows.push_back({.card = card, .count = 1});
    }
    Enemy enemy = enemies::all.at(state_.fight);
    enemy.health = enemy_health_after(enemy.health, state_.continues);
    return Fight(seed_of_this_try(), rows, enemy, order_, state_.health);
}

std::uint64_t Way::seed_of_this_try() const {
    const std::uint64_t fight_seed = fight_seeds_.at(state_.fight);
    if (state_.continues == 0) {
        return fight_seed;
    }
    const auto later_tries = static_cast<std::uint64_t>(state_.continues) - 1;
    Random seeds(fight_seed, first_sequence_of_tries + later_tries);
    return next_seed(seeds);
}

std::optional<Reward> Way::end_fight(const FightState& result) {
    if (state_.stop != Stop::fight || result.outcome == Outcome::open) {
        return std::nullopt;
    }
    state_.health = result.player_health;
    if (result.outcome == Outcome::lost) {
        state_.stop = Stop::lost;
        return Reward{};
    }
    // Only the try that won gives points. If a lost one gave some too, a player could
    // lose on purpose and get more than the next try costs.
    state_.score.add(ScorePart::enemies, 1);
    state_.score.add(ScorePart::cards_on_beat, result.cards_on_beat);
    state_.score.add(ScorePart::overdrives, result.overdrives);
    if (state_.fight + 1 == enemies::all.size()) {
        state_.score.add(ScorePart::health, state_.health);
        state_.stop = Stop::won;
        return Reward{};
    }
    const Reward reward{
        .health = std::min(health_after_a_fight, most_health - state_.health),
        .tokens = tokens_for_a_fight,
        .overdrive_tokens = std::min(result.overdrives, most_overdrive_tokens),
    };
    state_.health += reward.health;
    state_.tokens += reward.tokens + reward.overdrive_tokens;
    state_.bought = {};
    state_.bought_card.reset();
    offer_cards();
    state_.stop = Stop::new_card;
    return reward;
}

bool Way::try_again() {
    if (state_.stop != Stop::lost) {
        return false;
    }
    ++state_.continues;
    state_.score.add(ScorePart::continues, 1);
    state_.health = most_health;
    state_.stop = Stop::fight;
    return true;
}

void Way::offer_cards() {
    std::vector<Card> cards;
    std::ranges::copy_if(cards::all, std::back_inserter(cards),
                         [](const Card& card) { return !is_in_start_pack(card); });
    const auto draw = [&](Card& card) {
        const auto place =
            static_cast<std::ptrdiff_t>(offers_.below(static_cast<std::uint32_t>(cards.size())));
        card = cards[static_cast<std::size_t>(place)];
        cards.erase(cards.begin() + place);
    };
    std::ranges::for_each(state_.new_cards, draw);
    std::ranges::for_each(state_.cards_for_sale, draw);
}

bool Way::take_new_card(std::size_t place) {
    if (state_.stop != Stop::new_card || place >= state_.new_cards.size()) {
        return false;
    }
    state_.pack.push_back(state_.new_cards.at(place));
    state_.stop = Stop::prize_counter;
    return true;
}

bool Way::skip_new_card() {
    if (state_.stop != Stop::new_card) {
        return false;
    }
    state_.stop = Stop::prize_counter;
    return true;
}

Obstacle Way::obstacle_to(Prize prize) const noexcept {
    if (state_.bought.at(static_cast<std::size_t>(prize))) {
        return Obstacle::bought;
    }
    // These come before the tokens, because more tokens would not help.
    if (prize == Prize::health && state_.health >= most_health) {
        return Obstacle::full_health;
    }
    if (prize == Prize::take_out && state_.pack.size() <= fewest_cards) {
        return Obstacle::small_pack;
    }
    return tokens_short_of(prize) > 0 ? Obstacle::too_few_tokens : Obstacle::none;
}

int Way::tokens_short_of(Prize prize) const noexcept {
    return std::max(price_of(prize) - state_.tokens, 0);
}

bool Way::pay(Prize prize) {
    if (state_.stop != Stop::prize_counter || obstacle_to(prize) != Obstacle::none) {
        return false;
    }
    state_.tokens -= price_of(prize);
    state_.bought.at(static_cast<std::size_t>(prize)) = true;
    return true;
}

bool Way::buy_card(std::size_t place) {
    if (place >= state_.cards_for_sale.size() || !pay(Prize::card)) {
        return false;
    }
    state_.pack.push_back(state_.cards_for_sale.at(place));
    state_.bought_card = place;
    return true;
}

bool Way::buy_health() {
    if (!pay(Prize::health)) {
        return false;
    }
    state_.health = std::min(state_.health + health_of_a_prize, most_health);
    return true;
}

bool Way::take_out_card(std::size_t place) {
    if (place >= state_.pack.size() || !pay(Prize::take_out)) {
        return false;
    }
    state_.pack.erase(state_.pack.begin() + static_cast<std::ptrdiff_t>(place));
    return true;
}

bool Way::leave_prize_counter() {
    if (state_.stop != Stop::prize_counter) {
        return false;
    }
    ++state_.fight;
    state_.continues = 0;
    state_.stop = Stop::fight;
    return true;
}

} // namespace insert_beat::rules
