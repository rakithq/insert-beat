#include "rakit_test.hpp"
#include "rules/random.hpp"

#include <array>
#include <cstdint>

using insert_beat::rules::Random;

// The values come from the PCG32 reference program pcg32-demo
// (https://github.com/imneme/pcg-c-basic) with its seed 42 and its sequence 54.
TEST_CASE("a seed gives the numbers of the PCG32 reference program") {
    constexpr std::array<std::uint32_t, 6> expected{
        0xa15c02b7, 0x7b47f409, 0xba1d3330, 0x83d2f293, 0xbfa4784b, 0xcbed606e,
    };
    Random random(42);
    for (const std::uint32_t value : expected) {
        CHECK(random.next() == value);
    }
}

// The expected values come from pcg32_boundedrand_r of the same program. With
// this bound, a quarter of the numbers must be thrown away: without that, the
// low values would come up too often. The 11th value is the first one that comes
// after such numbers.
TEST_CASE("a number below a bound has no bias to the low values") {
    constexpr std::uint32_t bound = 3221225472U;
    constexpr std::array<std::uint32_t, 12> expected{
        2707161783, 2068313097, 3122475824, 2211639955, 3215226955, 200106094,
        3217466285, 2167406445, 639578202,  959990672,  762865702,  2721289578,
    };
    Random random(42);
    for (const std::uint32_t value : expected) {
        CHECK(random.below(bound) == value);
    }
}
