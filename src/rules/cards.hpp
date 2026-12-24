// The cards: one row for each card.
#pragma once

#include <array>
#include <cstdint>

namespace insert_beat::rules {

enum class CardKind : std::uint8_t { attack, defence, rhythm };

// What a card does more when it is on the beat.
struct Bonus {
    int damage = 0;
    int block = 0;
    // The number of cards that the player draws.
    int cards = 0;
};

struct Card {
    // The name of the card in the code and in the language files. It ends with a
    // zero.
    const char* id = "";
    CardKind kind = CardKind::attack;
    int energy = 0;
    int damage = 0;
    int block = 0;
    Bonus bonus;
    // The next card counts as on the beat.
    bool next_on_beat = false;
};

namespace cards {

// clang-format off
inline constexpr Card quick_jab  {.id = "quick_jab",   .kind = CardKind::attack,  .energy = 1, .damage = 6, .bonus = {.damage = 3}};
inline constexpr Card coin_shield{.id = "coin_shield", .kind = CardKind::defence, .energy = 1, .block = 5,  .bonus = {.block = 3}};
inline constexpr Card metronome  {.id = "metronome",   .kind = CardKind::rhythm,  .energy = 0,              .bonus = {.cards = 1}, .next_on_beat = true};
// clang-format on

} // namespace cards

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
