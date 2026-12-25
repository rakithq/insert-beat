// The random numbers of a fight.
#pragma once

#include <cstdint>

namespace insert_beat::rules {

// The same seed gives the same numbers on each computer, so a test can play the
// same fight again. The generators of <random> are the same everywhere too, but
// its distributions are not.
//
// The generator is PCG32 (https://www.pcg-random.org).
class Random {
  public:
    // The sequence of the reference program of PCG.
    static constexpr std::uint64_t usual_sequence = 54;

    // Two generators with the same seed and other sequences have nothing in common.
    explicit Random(std::uint64_t seed, std::uint64_t sequence = usual_sequence) noexcept;

    // The next number, from 0 to 2^32 - 1.
    [[nodiscard]] std::uint32_t next() noexcept;

    // A number from 0 to `bound` - 1, all equally likely. `bound` is at least 1.
    [[nodiscard]] std::uint32_t below(std::uint32_t bound) noexcept;

  private:
    // It selects the sequence, and it is odd.
    std::uint64_t increment_ = 1;
    std::uint64_t state_ = 0;
};

} // namespace insert_beat::rules
