// The enemies: one row for each enemy.
#pragma once

#include <array>
#include <span>

namespace insert_beat::rules {

struct EnemyAction {
    int damage = 0;
    // The damage that the enemy stops in the next turn of the player.
    int block = 0;
    // The enemy takes one card from the next hand of the player.
    bool grab = false;
};

struct Enemy {
    int health = 0;
    // The enemy does these actions in order, again and again.
    std::span<const EnemyAction> actions;
};

namespace enemies {

inline constexpr std::array<EnemyAction, 3> claw_machine_actions{
    {
        {.damage = 7},
        {.damage = 5, .grab = true},
        {.damage = 9},
    },
};

inline constexpr Enemy claw_machine{.health = 50, .actions = claw_machine_actions};

} // namespace enemies

} // namespace insert_beat::rules
