// The three enemies and their tricks.
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::rules::Card;
using insert_beat::rules::Enemy;
using insert_beat::rules::EnemyAction;
using insert_beat::rules::EnemyTurn;
using insert_beat::rules::Fight;
using insert_beat::rules::LitBeats;
using insert_beat::rules::Outcome;
using insert_beat::rules::PackOrder;
using insert_beat::rules::PackRow;
using insert_beat::rules::PlayedCard;
using insert_beat::rules::PlayerHit;
namespace cards = insert_beat::rules::cards;
namespace enemies = insert_beat::rules::enemies;

namespace {

constexpr bool on_beat = true;
constexpr bool off_beat = false;

constexpr std::array<PackRow, 1> pack_of(const Card& card, int count = 10) {
    return {{{.card = card, .count = count}}};
}

PlayedCard play(Fight& fight, bool press = off_beat) {
    const std::optional<PlayedCard> played = fight.play(0, press);
    CHECK(played.has_value());
    return played.value_or(PlayedCard{});
}

EnemyTurn end_turn(Fight& fight) {
    const std::optional<EnemyTurn> turn = fight.end_turn();
    CHECK(turn.has_value());
    return turn.value_or(EnemyTurn{});
}

// The damage and the blocked damage of each hit, for example "4/2 6/0".
std::string text_of(const std::vector<PlayerHit>& hits) {
    std::string text;
    for (const PlayerHit& hit : hits) {
        text += std::format("{}{}/{}", text.empty() ? "" : " ", hit.damage, hit.blocked);
    }
    return text;
}

// The next actions of the enemy, for example "10 b8 6x2".
std::string actions_of(Fight& fight, int turns) {
    std::string text;
    for (int turn = 0; turn < turns; ++turn) {
        const EnemyAction& next = fight.state().next_action;
        text += text.empty() ? "" : " ";
        text += next.block > 0 ? std::format("b{}", next.block) : std::format("{}", next.damage);
        text += next.hits > 1 ? std::format("x{}", next.hits) : "";
        CHECK(fight.end_turn().has_value());
    }
    return text;
}

} // namespace

TEST_CASE("each enemy has its name, its health and its actions in order") {
    std::string names;
    for (const Enemy& enemy : enemies::all) {
        names += std::format("{} {}, ", enemy.id, enemy.health);
        const std::optional<Enemy> found = enemies::find(enemy.id);
        CHECK(found.value_or(Enemy{}).health == enemy.health);
    }
    CHECK(names == "claw_machine 50, dance_machine 70, oldest_machine 100, ");
    CHECK(!enemies::find("").has_value());
    CHECK(!enemies::find("claw").has_value());

    Fight claw(1, {}, enemies::claw_machine);
    CHECK(actions_of(claw, 4) == "7 5 9 7");
    Fight dance(1, {}, enemies::dance_machine);
    CHECK(actions_of(dance, 4) == "14 b8 8x2 14");
    Fight oldest(1, {}, enemies::oldest_machine);
    CHECK(actions_of(oldest, 5) == "11 7x2 b10 18 11");
}

// The hits of the enemy.

TEST_CASE("the block of the player stops the hits one after another") {
    static constexpr std::array<EnemyAction, 1> two_hits{{{.damage = 6, .hits = 2}}};
    constexpr Enemy enemy{.health = 100, .actions = two_hits};
    Fight fight(1, pack_of(cards::coin_shield), enemy);
    const EnemyTurn open = end_turn(fight);
    CHECK(text_of(open.hits) == "6/0 6/0");
    CHECK(open.damage == 12);
    CHECK(fight.state().player_health == 38);

    play(fight, on_beat);
    const EnemyTurn part = end_turn(fight);
    CHECK(text_of(part.hits) == "0/6 4/2");
    CHECK(part.damage == 4);
    CHECK(fight.state().player_health == 34);
    CHECK(fight.state().block == 0);

    play(fight, on_beat);
    play(fight, off_beat);
    CHECK(text_of(end_turn(fight).hits) == "0/6 0/6");
    CHECK(fight.state().player_health == 34);
}

TEST_CASE("after the last health of the player no more hits come") {
    static constexpr std::array<EnemyAction, 1> three_hits{{{.damage = 6, .hits = 3}}};
    constexpr Enemy enemy{.health = 100, .actions = three_hits};
    Fight fight(1, pack_of(cards::coin_shield), enemy, PackOrder::mixed, 8);
    CHECK(fight.state().player_health == 8);
    const EnemyTurn turn = end_turn(fight);
    CHECK(text_of(turn.hits) == "6/0 2/0");
    CHECK(turn.damage == 8);
    CHECK(fight.state().outcome == Outcome::lost);
}

TEST_CASE("an action with no damage has no hits") {
    Fight fight(1, {}, enemies::dance_machine);
    CHECK(end_turn(fight).hits.size() == 1);
    const EnemyTurn block = end_turn(fight);
    CHECK(block.hits.empty());
    CHECK(block.damage == 0);
    CHECK(fight.state().enemy_block == 8);
}

// The dance machine.

TEST_CASE("the dance machine lights two beats, and in the next turn two others") {
    std::set<LitBeats> pairs;
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        Fight fight(seed, {}, enemies::dance_machine);
        for (int turns = 0; turns < 4; ++turns) {
            const LitBeats lit = fight.state().lit_beats;
            CHECK(std::ranges::count(lit, true) == 2);
            pairs.insert(lit);
            end_turn(fight);
            CHECK(fight.state().lit_beats != lit);
        }
    }
    CHECK(pairs.size() == 6);
}

TEST_CASE("the lit beats do not change the cards of a seed") {
    constexpr Enemy dark{
        .health = 70,
        .actions = enemies::dance_machine_actions,
    };
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        Fight one(seed, insert_beat::rules::start_pack, enemies::dance_machine);
        Fight other(seed, insert_beat::rules::start_pack, dark);
        for (int turns = 0; turns < 5; ++turns) {
            CHECK(std::ranges::equal(
                one.state().hand, other.state().hand, {},
                [](const Card& card) { return std::string_view(card.id); },
                [](const Card& card) { return std::string_view(card.id); }));
            end_turn(one);
            end_turn(other);
        }
    }
}

TEST_CASE("the same seed lights the same beats") {
    Fight one(3, {}, enemies::dance_machine);
    Fight other(3, insert_beat::rules::start_pack, enemies::dance_machine);
    for (int turns = 0; turns < 5; ++turns) {
        CHECK(one.state().lit_beats == other.state().lit_beats);
        end_turn(one);
        end_turn(other);
    }
}

TEST_CASE("the other enemies have all beats lit in each turn") {
    for (const Enemy& enemy : {enemies::claw_machine, enemies::oldest_machine}) {
        Fight fight(1, {}, enemy);
        for (int turns = 0; turns < 4; ++turns) {
            CHECK(std::ranges::count(fight.state().lit_beats, true) == 4);
            end_turn(fight);
        }
    }
}

// The oldest machine.

namespace {

constexpr std::array<EnemyAction, 3> sleepy_actions{
    {
        {.damage = 4, .hits = 2},
        {.block = 5},
        {.damage = 7},
    },
};
constexpr Enemy sleepy{.health = 40, .actions = sleepy_actions, .awake_damage = 3};

// The places of the hits that woke the enemy up.
std::vector<std::size_t> waking_hits(const PlayedCard& played) {
    std::vector<std::size_t> places;
    for (std::size_t place = 0; place < played.hits.size(); ++place) {
        if (played.hits[place].wakes) {
            places.push_back(place);
        }
    }
    return places;
}

} // namespace

TEST_CASE("the enemy sleeps while it has more than half of its health, and then it wakes up") {
    Fight fight(1, pack_of(cards::quick_jab), sleepy);
    for (int plays = 0; plays < 3; ++plays) {
        CHECK(!play(fight).woke_up);
    }
    CHECK(fight.state().enemy_health == 22);
    CHECK(!fight.state().awake);
    CHECK(fight.state().next_action.damage == 4);
    CHECK(text_of(end_turn(fight).hits) == "4/0 4/0");
    CHECK(play(fight).woke_up);
    CHECK(fight.state().enemy_health == 16);
    CHECK(fight.state().awake);
}

TEST_CASE("exactly half of the health is enough to wake up") {
    constexpr Enemy enemy{.health = 12, .actions = sleepy_actions, .awake_damage = 3};
    Fight fight(1, pack_of(cards::quick_jab), enemy);
    const PlayedCard played = play(fight);
    CHECK(fight.state().enemy_health == 6);
    CHECK(played.woke_up);
    CHECK(waking_hits(played) == std::vector<std::size_t>{0});
    CHECK(fight.state().awake);
    CHECK(fight.state().next_action.damage == 7);
    CHECK(text_of(end_turn(fight).hits) == "7/0 7/0");
}

TEST_CASE("an awake enemy stays awake, and its block does not grow") {
    constexpr Enemy enemy{.health = 100, .actions = sleepy_actions, .awake_damage = 3};
    Fight fight(1, pack_of(cards::final_round), enemy);
    play(fight, on_beat);
    CHECK(!fight.state().awake);
    end_turn(fight);
    const PlayedCard played = play(fight, on_beat);
    CHECK(played.woke_up);
    CHECK(fight.state().next_action.damage == 0);
    CHECK(fight.state().next_action.block == 5);
    CHECK(end_turn(fight).hits.empty());
    CHECK(fight.state().enemy_block == 5);
    CHECK(fight.state().next_action.damage == 10);
    // Only one card wakes it.
    CHECK(!play(fight).woke_up);
    CHECK(fight.state().next_action.damage == 10);
    CHECK(end_turn(fight).damage == 10);
    CHECK(fight.state().next_action.damage == 7);
}

TEST_CASE(
    "the hit that takes the health to the half wakes the enemy, also in the middle of a card") {
    constexpr Enemy enemy{.health = 20, .actions = sleepy_actions, .awake_damage = 3};
    // 20, 16, 12, then 8, 4: the first hit of the second card.
    Fight fight(1, pack_of(cards::double_tap), enemy);
    CHECK(!play(fight).woke_up);
    CHECK(waking_hits(play(fight)) == std::vector<std::size_t>{0});
    // 20, 18, 16, 14, then 12, 10, 8: the second hit of the second card.
    Fight other(1, pack_of(cards::button_mash), enemy);
    CHECK(!play(other).woke_up);
    const PlayedCard second = play(other);
    CHECK(waking_hits(second) == std::vector<std::size_t>{1});
    CHECK(second.hits.size() == 3);
}

TEST_CASE("the hit of Bass boost can wake the enemy") {
    constexpr Enemy enemy{.health = 4, .actions = sleepy_actions, .awake_damage = 3};
    const std::array<PackRow, 2> pack{
        {
            {.card = cards::bass_boost, .count = 1},
            {.card = cards::side_step, .count = 1},
        },
    };
    Fight fight(1, pack, enemy, PackOrder::written);
    play(fight);
    const PlayedCard played = play(fight, on_beat);
    REQUIRE(played.hits.size() == 1);
    CHECK(played.hits.front().from_bass);
    CHECK(played.hits.front().wakes);
    CHECK(played.woke_up);
}

TEST_CASE("an enemy that loses all of its health does not wake up") {
    constexpr Enemy enemy{.health = 6, .actions = sleepy_actions, .awake_damage = 3};
    Fight fight(1, pack_of(cards::double_tap), enemy);
    const PlayedCard played = play(fight);
    CHECK(fight.state().outcome == Outcome::won);
    CHECK(!played.woke_up);
    CHECK(waking_hits(played).empty());
    CHECK(!fight.state().awake);
}

TEST_CASE("the other enemies never wake up") {
    for (const Enemy& enemy : {enemies::claw_machine, enemies::dance_machine}) {
        Fight fight(1, pack_of(cards::final_round), enemy);
        while (fight.state().outcome == Outcome::open && fight.state().enemy_health > 20) {
            CHECK(!play(fight).woke_up);
            end_turn(fight);
        }
        CHECK(!fight.state().awake);
    }
}

TEST_CASE("the oldest machine wakes up at 50 health") {
    Fight fight(1, pack_of(cards::final_round), enemies::oldest_machine);
    play(fight, on_beat);
    end_turn(fight);
    CHECK(fight.state().enemy_health == 70);
    CHECK(fight.state().next_action.damage == 7);
    CHECK(play(fight).woke_up);
    CHECK(fight.state().enemy_health == 50);
    CHECK(fight.state().next_action.damage == 10);
    CHECK(text_of(end_turn(fight).hits) == "10/0 10/0");
}
