// The enemies: one row for each enemy.
#pragma once

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace insert_beat::rules {

struct EnemyAction {
    // The enemy does this damage with each of its hits.
    int damage = 0;
    int hits = 1;
    // The damage that the enemy stops in the next turn of the player.
    int block = 0;
    // The enemy takes one card from the next hand of the player.
    bool grab = false;
};

struct Enemy {
    // The name of the enemy in the code and in the language files. It ends with a
    // zero.
    const char* id = "";
    int health = 0;
    // The enemy does these actions in order, again and again.
    std::span<const EnemyAction> actions;
    // Only two of the four beats of a bar are lit, and each turn has another pair.
    bool lights_two_beats = false;
    // The enemy wakes up at half of its health, and then each of its hits does this
    // much more damage. 0: it never wakes up.
    int awake_damage = 0;
};

namespace enemies {

inline constexpr std::array<EnemyAction, 3> claw_machine_actions{
    {
        {.damage = 7},
        {.damage = 5, .grab = true},
        {.damage = 9},
    },
};

inline constexpr std::array<EnemyAction, 3> dance_machine_actions{
    {
        {.damage = 10},
        {.block = 8},
        {.damage = 6, .hits = 2},
    },
};

inline constexpr std::array<EnemyAction, 4> oldest_machine_actions{
    {
        {.damage = 10},
        {.damage = 5, .hits = 2},
        {.block = 10},
        {.damage = 15},
    },
};

inline constexpr Enemy claw_machine{
    .id = "claw_machine",
    .health = 50,
    .actions = claw_machine_actions,
};
inline constexpr Enemy dance_machine{
    .id = "dance_machine",
    .health = 70,
    .actions = dance_machine_actions,
    .lights_two_beats = true,
};
inline constexpr Enemy oldest_machine{
    .id = "oldest_machine",
    .health = 100,
    .actions = oldest_machine_actions,
    .awake_damage = 3,
};

// In the order of the game.
inline constexpr std::array all{claw_machine, dance_machine, oldest_machine};

// The enemy with this name, or nothing when there is none.
constexpr std::optional<Enemy> find(std::string_view id) {
    for (const Enemy& enemy : all) {
        if (enemy.id == id) {
            return enemy;
        }
    }
    return std::nullopt;
}

} // namespace enemies

} // namespace insert_beat::rules
