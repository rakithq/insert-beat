#include "rules/random.hpp"

#include <bit>
#include <cstdint>

namespace insert_beat::rules {

namespace {

constexpr std::uint64_t multiplier = 6364136223846793005U;
// PCG32 has many sequences, and an odd increment selects one. A fight needs only
// one: this is sequence 54, the one of the reference program.
constexpr std::uint64_t increment = (54U << 1U) | 1U;

} // namespace

Random::Random(std::uint64_t seed) noexcept
    : state_(((increment + seed) * multiplier) + increment) {}

std::uint32_t Random::next() noexcept {
    const std::uint64_t old = state_;
    state_ = (old * multiplier) + increment;
    // The output function "XSH RR" of PCG: a xorshift, then a rotation by the
    // five highest bits.
    constexpr unsigned rotation_shift = 59;
    const auto shifted = static_cast<std::uint32_t>(((old >> 18U) ^ old) >> 27U);
    return std::rotr(shifted, static_cast<int>(old >> rotation_shift));
}

std::uint32_t Random::below(std::uint32_t bound) noexcept {
    // 2^32 is mostly not a multiple of the bound, so the lowest numbers would
    // give some values once more than the others. Throw those numbers away.
    const std::uint32_t first_fair = (0U - bound) % bound;
    std::uint32_t value = next();
    while (value < first_fair) {
        value = next();
    }
    return value % bound;
}

} // namespace insert_beat::rules
