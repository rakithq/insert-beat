// The cards: one row for each card.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace insert_beat::rules {

enum class CardKind : std::uint8_t { attack, defence, rhythm, power };

// What the power cards do until the end of the fight.
struct Powers {
    // Each hit of an attack does this much more damage.
    int attack_damage = 0;
    // The damage of the hit that comes with each card on the beat.
    int beat_damage = 0;
    // The block at the start of each turn.
    int turn_block = 0;
};

// What a card does more when it is on the beat. An overdrive gives all of it
// twice.
struct Bonus {
    // For each hit.
    int damage = 0;
    int hits = 0;
    int block = 0;
    int health = 0;
    // The number of cards that the player draws.
    int cards = 0;
    int energy = 0;
    Powers powers{};
};

struct Card {
    // The name of the card in the code and in the language files. It ends with a
    // zero.
    const char* id = "";
    CardKind kind = CardKind::attack;
    int energy = 0;
    // An attack does this damage with each of its hits.
    int damage = 0;
    int hits = 1;
    int block = 0;
    int health = 0;
    // The number of cards that the player draws.
    int cards = 0;
    Powers powers{};
    Bonus bonus{};
    // The block of the enemy does not stop the hits.
    bool through_block = false;
    // The next card counts as on the beat.
    bool next_on_beat = false;
    // The other cards of the hand go away, and the player draws as many again.
    bool new_hand = false;
    // A miss does not turn the lamps off until the end of the turn.
    bool keeps_lamps = false;
    // The card leaves the fight after it is played.
    bool once = false;
};

namespace cards {

// clang-format off
inline constexpr Card quick_jab    {.id = "quick_jab",     .kind = CardKind::attack,  .energy = 1, .damage = 6,               .bonus = {.damage = 3}};
inline constexpr Card button_mash  {.id = "button_mash",   .kind = CardKind::attack,  .energy = 1, .damage = 2,  .hits = 3,   .bonus = {.hits = 1}};
inline constexpr Card double_tap   {.id = "double_tap",    .kind = CardKind::attack,  .energy = 1, .damage = 4,  .hits = 2,   .bonus = {.damage = 1}};
inline constexpr Card combo_starter{.id = "combo_starter", .kind = CardKind::attack,  .energy = 1, .damage = 5,               .bonus = {.cards = 1}};
inline constexpr Card token_toss   {.id = "token_toss",    .kind = CardKind::attack,  .energy = 0, .damage = 4,               .bonus = {.damage = 3}};
inline constexpr Card heavy_kick   {.id = "heavy_kick",    .kind = CardKind::attack,  .energy = 2, .damage = 13,              .bonus = {.damage = 6}};
inline constexpr Card laser        {.id = "laser",         .kind = CardKind::attack,  .energy = 2, .damage = 10,              .bonus = {.damage = 4}, .through_block = true};
inline constexpr Card final_round  {.id = "final_round",   .kind = CardKind::attack,  .energy = 3, .damage = 20,              .bonus = {.damage = 10}};

inline constexpr Card coin_shield  {.id = "coin_shield",   .kind = CardKind::defence, .energy = 1, .block = 5,                .bonus = {.block = 3}};
inline constexpr Card side_step    {.id = "side_step",     .kind = CardKind::defence, .energy = 0, .block = 3,                .bonus = {.block = 2}};
inline constexpr Card screen_saver {.id = "screen_saver",  .kind = CardKind::defence, .energy = 1, .block = 6,                .bonus = {.cards = 1}};
inline constexpr Card tilt_guard   {.id = "tilt_guard",    .kind = CardKind::defence, .energy = 2, .block = 12,               .bonus = {.block = 5}};
inline constexpr Card extra_life   {.id = "extra_life",    .kind = CardKind::defence, .energy = 1, .health = 4,               .bonus = {.health = 3}, .once = true};

inline constexpr Card metronome    {.id = "metronome",     .kind = CardKind::rhythm,  .energy = 0,                            .bonus = {.cards = 1},  .next_on_beat = true};
inline constexpr Card drum_fill    {.id = "drum_fill",     .kind = CardKind::rhythm,  .energy = 1, .cards = 2,                .bonus = {.energy = 1}};
inline constexpr Card remix        {.id = "remix",         .kind = CardKind::rhythm,  .energy = 1,                            .bonus = {.cards = 1},  .new_hand = true};
inline constexpr Card hold_the_note{.id = "hold_the_note", .kind = CardKind::rhythm,  .energy = 1,                            .bonus = {.block = 4},  .keeps_lamps = true};

inline constexpr Card high_score   {.id = "high_score",    .kind = CardKind::power,   .energy = 2, .powers = {.attack_damage = 2}, .bonus = {.powers = {.attack_damage = 1}}, .once = true};
inline constexpr Card bass_boost   {.id = "bass_boost",    .kind = CardKind::power,   .energy = 2, .powers = {.beat_damage = 2},   .bonus = {.powers = {.beat_damage = 1}},   .once = true};
inline constexpr Card neon_glow    {.id = "neon_glow",     .kind = CardKind::power,   .energy = 1, .powers = {.turn_block = 2},    .bonus = {.powers = {.turn_block = 1}},    .once = true};

inline constexpr std::array all{
    quick_jab,   button_mash, double_tap,   combo_starter, token_toss, heavy_kick, laser, final_round,
    coin_shield, side_step,   screen_saver, tilt_guard,    extra_life,
    metronome,   drum_fill,   remix,        hold_the_note,
    high_score,  bass_boost,  neon_glow,
};
// clang-format on

// The card with this name, or nothing when there is none.
constexpr std::optional<Card> find(std::string_view id) {
    for (const Card& card : all) {
        if (card.id == id) {
            return card;
        }
    }
    return std::nullopt;
}

} // namespace cards

// The damage of each hit of an attack that misses the beat.
constexpr int hit_damage(const Card& attack, const Powers& powers) noexcept {
    return attack.damage + powers.attack_damage;
}

// A number of equal cards in a pack.
struct PackRow {
    Card card;
    int count = 0;
};

// The pack at the start of a game.
inline constexpr std::array<PackRow, 3> start_pack{
    {
        {.card = cards::quick_jab, .count = 5},
        {.card = cards::coin_shield, .count = 4},
        {.card = cards::metronome, .count = 1},
    },
};

} // namespace insert_beat::rules
