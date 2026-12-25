// The way through one game, from the first fight to the last one.
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/fight.hpp"
#include "rules/score.hpp"
#include "rules/way.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::rules::Card;
using insert_beat::rules::Fight;
using insert_beat::rules::FightState;
using insert_beat::rules::Obstacle;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackOrder;
using insert_beat::rules::PackRow;
using insert_beat::rules::Prize;
using insert_beat::rules::ScorePart;
using insert_beat::rules::Stop;
using insert_beat::rules::Way;
namespace cards = insert_beat::rules::cards;
namespace rules = insert_beat::rules;

namespace {

using Ids = std::vector<std::string>;

Ids ids_of(const auto& some_cards) {
    Ids ids;
    for (const Card& card : some_cards) {
        ids.emplace_back(card.id);
    }
    return ids;
}

int count_of(const Way& way, std::string_view id) {
    return static_cast<int>(std::ranges::count_if(
        way.state().pack, [&](const Card& card) { return std::string_view(card.id) == id; }));
}

// The result of a won fight.
FightState won(int health, int overdrives = 0) {
    FightState result;
    result.player_health = health;
    result.overdrives = overdrives;
    result.outcome = Outcome::won;
    return result;
}

FightState lost() {
    FightState result;
    result.outcome = Outcome::lost;
    return result;
}

// At the first prize counter, with this health and 15 tokens and the ones for the
// overdrives.
Way at_counter(int health, int overdrives = 0, std::uint64_t seed = 7) {
    Way way(seed);
    way.end_fight(won(health - rules::health_after_a_fight, overdrives));
    way.skip_new_card();
    return way;
}

} // namespace

TEST_CASE("a game starts at the first fight with the start pack, full health and no tokens") {
    const Way way(7);
    CHECK(way.state().stop == Stop::fight);
    CHECK(way.state().fight == 0);
    CHECK(way.state().health == 50);
    CHECK(way.state().tokens == 0);
    CHECK(way.state().pack.size() == 10);
    CHECK(count_of(way, "quick_jab") == 5);
    CHECK(count_of(way, "coin_shield") == 4);
    CHECK(count_of(way, "metronome") == 1);
}

TEST_CASE("the first fight is the one that its seed always gave") {
    const Fight fight = Way(7).make_fight();
    CHECK(std::string_view(fight.enemy().id) == "claw_machine");
    CHECK(ids_of(fight.state().hand) == ids_of(Fight(7).state().hand));
    CHECK(fight.state().player_health == 50);
}

namespace {

// From a won fight to the start of the next one, with the first new card.
void go_on(Way& way) {
    CHECK(way.state().stop == Stop::new_card);
    CHECK(way.take_new_card(0));
    CHECK(way.state().stop == Stop::prize_counter);
    CHECK(way.leave_prize_counter());
    CHECK(way.state().stop == Stop::fight);
}

} // namespace

TEST_CASE("the way goes through both stops between the fights and ends after the third one") {
    Way way(7);
    CHECK(std::string_view(way.make_fight().enemy().id) == "claw_machine");
    CHECK(way.end_fight(won(30)).has_value());
    go_on(way);
    CHECK(way.state().fight == 1);
    CHECK(std::string_view(way.make_fight().enemy().id) == "dance_machine");
    CHECK(way.end_fight(won(30)).has_value());
    go_on(way);
    CHECK(way.state().fight == 2);
    CHECK(std::string_view(way.make_fight().enemy().id) == "oldest_machine");
    CHECK(way.end_fight(won(30)).has_value());
    CHECK(way.state().stop == Stop::won);
    CHECK(way.state().pack.size() == 12);
}

TEST_CASE("a lost fight gives nothing, and the way stops there") {
    Way way(7);
    REQUIRE(way.end_fight(lost()).has_value());
    CHECK(way.state().stop == Stop::lost);
    CHECK(way.state().health == 0);
    CHECK(way.state().tokens == 0);
    CHECK(!way.end_fight(won(30)).has_value());
}

TEST_CASE("the player can continue after a lost fight, with full health and the same cards") {
    Way way = at_counter(30, 3);
    way.buy_card(1);
    way.leave_prize_counter();
    const Ids pack = ids_of(way.state().pack);
    REQUIRE(way.state().tokens == 10);
    REQUIRE(way.end_fight(lost()).has_value());
    CHECK(way.try_again());
    CHECK(way.state().stop == Stop::fight);
    CHECK(way.state().fight == 1);
    CHECK(way.state().health == 50);
    CHECK(way.state().tokens == 10);
    CHECK(ids_of(way.state().pack) == pack);
    const Fight fight = way.make_fight();
    CHECK(std::string_view(fight.enemy().id) == "dance_machine");
    CHECK(fight.state().player_health == 50);
}

namespace {

// Loses this fight, and continues.
void lose_and_continue(Way& way, int times = 1) {
    for (int time = 0; time < times; ++time) {
        CHECK(way.end_fight(lost()).has_value());
        CHECK(way.try_again());
    }
}

} // namespace

TEST_CASE("the enemy has 10% of its full health less for each time, but never less than 10%") {
    constexpr std::array<int, 12> claw_machine{50, 45, 40, 35, 30, 25, 20, 15, 10, 5, 5, 5};
    Way way(7);
    for (const int health : claw_machine) {
        CHECK(way.make_fight().state().enemy_health == health);
        lose_and_continue(way);
    }
    CHECK(rules::enemy_health_after(70, 1) == 63);
    CHECK(rules::enemy_health_after(100, 3) == 70);
    CHECK(rules::enemy_health_after(100, 1000) == 10);
}

TEST_CASE("the next enemy has its full health again") {
    Way way(7);
    lose_and_continue(way, 2);
    CHECK(way.state().continues == 2);
    way.end_fight(won(30));
    go_on(way);
    CHECK(way.state().continues == 0);
    CHECK(way.make_fight().state().enemy_health == 70);
    lose_and_continue(way);
    CHECK(way.make_fight().state().enemy_health == 63);
}

TEST_CASE("the oldest machine wakes up at half of the health that it has in this try") {
    const std::array<PackRow, 1> lasers{{{.card = cards::laser, .count = 20}}};
    Way way(7, lasers);
    for (int fight = 0; fight < 2; ++fight) {
        way.end_fight(won(30));
        way.skip_new_card();
        way.leave_prize_counter();
    }
    lose_and_continue(way, 6);
    Fight fight = way.make_fight();
    REQUIRE(fight.state().enemy_health == 40);
    fight.play(0, false);
    CHECK(fight.state().enemy_health == 30);
    CHECK(!fight.state().awake);
    fight.end_turn();
    fight.play(0, false);
    CHECK(fight.state().enemy_health == 20);
    CHECK(fight.state().awake);
}

TEST_CASE("each try has its own order of the cards, and the same one in each game of this seed") {
    std::set<Ids> hands;
    Way way(7);
    Way same(7);
    for (int attempt = 0; attempt < 10; ++attempt) {
        // A second turn too, because two hands of five cards can be equal by chance.
        Fight fight = way.make_fight();
        Ids seen = ids_of(fight.state().hand);
        fight.end_turn();
        const Ids second = ids_of(fight.state().hand);
        seen.insert(seen.end(), second.begin(), second.end());
        hands.insert(seen);
        CHECK(ids_of(same.make_fight().state().hand) == ids_of(way.make_fight().state().hand));
        lose_and_continue(way);
        lose_and_continue(same);
    }
    CHECK(hands.size() >= 9);
}

TEST_CASE("a lost fight does not change which cards come later") {
    Way loses(7);
    Way wins(7);
    lose_and_continue(loses, 3);
    for (Way* const way : {&loses, &wins}) {
        way->end_fight(won(30));
    }
    CHECK(ids_of(loses.state().new_cards) == ids_of(wins.state().new_cards));
    CHECK(ids_of(loses.state().cards_for_sale) == ids_of(wins.state().cards_for_sale));
    for (Way* const way : {&loses, &wins}) {
        go_on(*way);
    }
    CHECK(ids_of(loses.make_fight().state().hand) == ids_of(wins.make_fight().state().hand));
}

TEST_CASE("the health goes on to the next fight, with 10 more, but never over 50") {
    Way way(7);
    const auto reward = way.end_fight(won(23));
    REQUIRE(reward.has_value());
    CHECK(reward->health == 10);
    CHECK(way.state().health == 33);
    way.skip_new_card();
    way.leave_prize_counter();
    CHECK(way.make_fight().state().player_health == 33);

    const auto small = way.end_fight(won(46));
    REQUIRE(small.has_value());
    CHECK(small->health == 4);
    CHECK(way.state().health == 50);
}

TEST_CASE("a won fight gives 15 tokens, and one for each overdrive up to 5 more") {
    for (const int overdrives : {0, 1, 5, 6, 20}) {
        Way way(7);
        const auto reward = way.end_fight(won(30, overdrives));
        REQUIRE(reward.has_value());
        CHECK(reward->tokens == 15);
        CHECK(reward->overdrive_tokens == std::min(overdrives, 5));
        CHECK(way.state().tokens == 15 + std::min(overdrives, 5));
    }
}

TEST_CASE("tokens that are left go on to the next counter") {
    Way way = at_counter(30, 2);
    REQUIRE(way.buy_card(0));
    CHECK(way.state().tokens == 9);
    way.leave_prize_counter();
    way.end_fight(won(30));
    CHECK(way.state().tokens == 24);
}

TEST_CASE("the last fight gives no health and no tokens") {
    Way way = at_counter(30);
    way.leave_prize_counter();
    way.end_fight(won(30));
    way.skip_new_card();
    way.leave_prize_counter();
    const auto reward = way.end_fight(won(21, 3));
    REQUIRE(reward.has_value());
    CHECK(reward->health == 0);
    CHECK(reward->tokens == 0);
    CHECK(reward->overdrive_tokens == 0);
    CHECK(way.state().health == 21);
    CHECK(way.state().tokens == 30);
    CHECK(!way.leave_prize_counter());
}

TEST_CASE("the player gets one of the three new cards, or none") {
    Way way(7);
    way.end_fight(won(30));
    const Card card = way.state().new_cards.at(1);
    CHECK(!way.take_new_card(3));
    CHECK(way.state().stop == Stop::new_card);
    CHECK(way.take_new_card(1));
    CHECK(way.state().pack.size() == 11);
    CHECK(std::string_view(way.state().pack.back().id) == card.id);
    CHECK(!way.take_new_card(1));
    CHECK(way.state().pack.size() == 11);

    CHECK(at_counter(30).state().pack.size() == 10);
}

TEST_CASE("a new card is in the next fight") {
    // In the written order, the new card is the last one of 11.
    Way way(7, rules::start_pack, PackOrder::written);
    way.end_fight(won(50));
    const Card card = way.state().new_cards.front();
    way.take_new_card(0);
    way.leave_prize_counter();
    Fight fight = way.make_fight();
    fight.end_turn();
    fight.end_turn();
    REQUIRE(!fight.state().hand.empty());
    CHECK(std::string_view(fight.state().hand.front().id) == card.id);
}

TEST_CASE("the six cards after a fight are different, and none is in the start pack") {
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        Way way(seed);
        for (int fight = 0; fight < 2; ++fight) {
            way.end_fight(won(30));
            Ids ids = ids_of(way.state().new_cards);
            const Ids for_sale = ids_of(way.state().cards_for_sale);
            ids.insert(ids.end(), for_sale.begin(), for_sale.end());
            const std::set<std::string> different(ids.begin(), ids.end());
            CHECK(different.size() == 6);
            for (const char* const id : {"quick_jab", "coin_shield", "metronome"}) {
                CHECK(!different.contains(id));
            }
            seen.insert(ids.begin(), ids.end());
            way.take_new_card(0);
            way.leave_prize_counter();
        }
    }
    CHECK(seen.size() == 17);
}

TEST_CASE("a card that the player already has can come again") {
    int again = 0;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        Way way(seed);
        way.end_fight(won(30));
        const std::string first = way.state().new_cards.front().id;
        way.take_new_card(0);
        way.leave_prize_counter();
        way.end_fight(won(30));
        again += static_cast<int>(std::ranges::count(ids_of(way.state().new_cards), first));
    }
    // 3 of 17 offers.
    CHECK(again > 15);
    CHECK(again < 60);
}

TEST_CASE("each prize costs its tokens and can be bought once in a visit") {
    Way way = at_counter(30, 4);
    REQUIRE(way.state().tokens == 19);

    const Card card = way.state().cards_for_sale.at(2);
    CHECK(way.buy_card(2));
    CHECK(way.state().tokens == 11);
    CHECK(std::string_view(way.state().pack.back().id) == card.id);
    CHECK(way.obstacle_to(Prize::card) == Obstacle::bought);
    CHECK(!way.buy_card(1));

    CHECK(way.buy_health());
    CHECK(way.state().tokens == 5);
    CHECK(way.state().health == 42);
    CHECK(way.obstacle_to(Prize::health) == Obstacle::bought);
    CHECK(!way.buy_health());

    CHECK(way.take_out_card(0));
    CHECK(way.state().tokens == 0);
    CHECK(count_of(way, "quick_jab") == 4);
    CHECK(way.obstacle_to(Prize::take_out) == Obstacle::bought);
    CHECK(!way.take_out_card(0));
    CHECK(way.state().pack.size() == 10);

    way.leave_prize_counter();
    way.end_fight(won(30));
    way.skip_new_card();
    for (const Prize prize : {Prize::card, Prize::health, Prize::take_out}) {
        CHECK(way.obstacle_to(prize) == Obstacle::none);
    }
}

TEST_CASE("the counter knows which card the player bought in this visit") {
    Way way = at_counter(30, 4);
    CHECK(!way.state().bought_card);
    CHECK(way.buy_card(2));
    CHECK(!way.buy_card(1));
    CHECK(way.state().bought_card == 2);

    way.leave_prize_counter();
    way.end_fight(won(30));
    way.skip_new_card();
    CHECK(!way.state().bought_card);
}

TEST_CASE("a prize that costs more than the tokens tells how many are missing") {
    Way way = at_counter(30);
    REQUIRE(way.buy_card(0));
    CHECK(way.obstacle_to(Prize::health) == Obstacle::none);
    CHECK(way.tokens_short_of(Prize::health) == 0);
    REQUIRE(way.buy_health());
    REQUIRE(way.state().tokens == 1);
    CHECK(way.obstacle_to(Prize::take_out) == Obstacle::too_few_tokens);
    CHECK(way.tokens_short_of(Prize::take_out) == 4);
    CHECK(!way.take_out_card(0));
    CHECK(way.state().pack.size() == 11);
    CHECK(way.state().tokens == 1);
}

TEST_CASE("the health of the counter stops at 50, and with full health nobody can buy it") {
    Way way = at_counter(45);
    CHECK(way.buy_health());
    CHECK(way.state().health == 50);

    Way full = at_counter(50);
    CHECK(full.obstacle_to(Prize::health) == Obstacle::full_health);
    CHECK(!full.buy_health());
    CHECK(full.state().tokens == 15);
}

TEST_CASE("the pack keeps at least 5 cards") {
    for (const int count : {5, 6}) {
        const std::array<PackRow, 1> pack{{{.card = cards::quick_jab, .count = count}}};
        Way way(7, pack);
        way.end_fight(won(30));
        way.skip_new_card();
        CHECK((way.obstacle_to(Prize::take_out) == Obstacle::small_pack) == (count == 5));
        CHECK(way.take_out_card(0) == (count == 6));
        CHECK(way.state().pack.size() == 5);
    }
}

TEST_CASE("a place with no card buys nothing and costs nothing") {
    Way way = at_counter(30);
    CHECK(!way.buy_card(3));
    CHECK(!way.take_out_card(10));
    CHECK(way.state().tokens == 15);
    CHECK(way.obstacle_to(Prize::card) == Obstacle::none);
    CHECK(way.obstacle_to(Prize::take_out) == Obstacle::none);
}

TEST_CASE("nothing happens at the wrong stop") {
    Way way(7);
    CHECK(!way.end_fight(Fight(7).state()).has_value());
    CHECK(!way.take_new_card(0));
    CHECK(!way.skip_new_card());
    CHECK(!way.buy_card(0));
    CHECK(!way.buy_health());
    CHECK(!way.take_out_card(0));
    CHECK(!way.leave_prize_counter());
    CHECK(!way.try_again());
    CHECK(way.state().stop == Stop::fight);
    CHECK(way.state().continues == 0);
    CHECK(way.state().pack.size() == 10);

    way.end_fight(won(30));
    CHECK(!way.end_fight(won(30)).has_value());
    CHECK(!way.buy_health());
    CHECK(!way.leave_prize_counter());
    CHECK(!way.try_again());
    CHECK(way.state().stop == Stop::new_card);
    CHECK(way.state().tokens == 15);
}

TEST_CASE("the same seed and the same choices give the same game") {
    const auto play = [](std::uint64_t seed) {
        Ids ids;
        Way way(seed);
        for (int fight = 0; fight < 2; ++fight) {
            way.end_fight(won(30));
            for (const auto& offer : {way.state().new_cards, way.state().cards_for_sale}) {
                const Ids offered = ids_of(offer);
                ids.insert(ids.end(), offered.begin(), offered.end());
            }
            way.take_new_card(0);
            way.leave_prize_counter();
            const Ids hand = ids_of(way.make_fight().state().hand);
            ids.insert(ids.end(), hand.begin(), hand.end());
        }
        return ids;
    };
    CHECK(play(7) == play(7));
    CHECK(play(7) != play(8));
}

// So a player who skips a card does not see other cards after the next fight.
TEST_CASE("the choices do not change which cards come later") {
    Way takes(7);
    Way skips(7);
    for (Way* const way : {&takes, &skips}) {
        way->end_fight(won(20, way == &takes ? 5 : 0));
    }
    takes.take_new_card(2);
    takes.buy_card(0);
    takes.buy_health();
    skips.skip_new_card();
    for (Way* const way : {&takes, &skips}) {
        way->leave_prize_counter();
        way->end_fight(won(20));
    }
    CHECK(ids_of(takes.state().new_cards) == ids_of(skips.state().new_cards));
    CHECK(ids_of(takes.state().cards_for_sale) == ids_of(skips.state().cards_for_sale));
}

// The score.

namespace {

FightState with_beat(FightState result, int cards_on_beat, int overdrives) {
    result.cards_on_beat = cards_on_beat;
    result.overdrives = overdrives;
    return result;
}

} // namespace

TEST_CASE("the score of a whole game with one second try") {
    Way way(7);
    CHECK(way.state().score.total() == 0);
    way.end_fight(with_beat(won(30), 8, 1));
    go_on(way);
    way.end_fight(with_beat(lost(), 30, 7));
    way.try_again();
    way.end_fight(with_beat(won(12), 12, 2));
    go_on(way);
    way.end_fight(with_beat(won(31), 21, 4));
    REQUIRE(way.state().stop == Stop::won);

    const rules::Score& score = way.state().score;
    CHECK(score.count(ScorePart::enemies) == 3);
    CHECK(score.points(ScorePart::enemies) == 3000);
    // The lost try gives no points, or a player could get more than the next try costs.
    CHECK(score.count(ScorePart::cards_on_beat) == 41);
    CHECK(score.points(ScorePart::cards_on_beat) == 410);
    CHECK(score.count(ScorePart::overdrives) == 7);
    CHECK(score.points(ScorePart::overdrives) == 700);
    // Only the health after the last fight.
    CHECK(score.count(ScorePart::health) == 31);
    CHECK(score.points(ScorePart::health) == 620);
    CHECK(score.count(ScorePart::continues) == 1);
    CHECK(score.points(ScorePart::continues) == -500);
    CHECK(score.total() == 4230);
}

TEST_CASE("each time that the player continues costs points, in all fights, but the total is "
          "never less than 0") {
    Way way(7);
    lose_and_continue(way, 2);
    CHECK(way.state().score.total() == 0);
    way.end_fight(won(1));
    go_on(way);
    CHECK(way.state().score.total() == 0);
    way.end_fight(won(1));
    go_on(way);
    CHECK(way.state().score.total() == 1000);
    lose_and_continue(way);
    CHECK(way.state().score.count(ScorePart::continues) == 3);
    way.end_fight(won(1));
    CHECK(way.state().score.total() == 1520);
}
