// The cards: one row for each card.
#pragma once

#include <array>
#include <cstdint>

namespace insert_beat::rules {

enum class CardKind : std::uint8_t { attack, defence, rhythm };

struct Card {
    // The name of the card in the code and in the language files. It ends with a
    // zero, so that the screen can use it as it is.
    const char* id = "";
    CardKind kind = CardKind::attack;
    int energy = 0;
    int damage = 0;
    int block = 0;
};

namespace cards {

// clang-format off
inline constexpr Card quick_jab  {.id = "quick_jab",   .kind = CardKind::attack,  .energy = 1, .damage = 6};
inline constexpr Card coin_shield{.id = "coin_shield", .kind = CardKind::defence, .energy = 1, .block = 5};
// Its effect needs the beat, so it does nothing here.
inline constexpr Card metronome  {.id = "metronome",   .kind = CardKind::rhythm,  .energy = 0};
// clang-format on

} // namespace cards

// A number of equal cards in a pack.
struct PackRow {
    Card card;
    int count = 0;
};

// The pack at the start of a game.
inline constexpr std::array<PackRow, 3> start_pack{{
    {.card = cards::quick_jab, .count = 5},
    {.card = cards::coin_shield, .count = 4},
    {.card = cards::metronome, .count = 1},
}};

} // namespace insert_beat::rules
