#include "game/sound_delay.hpp"
#include "rakit_test.hpp"

#include <array>
#include <cmath>
#include <optional>

using insert_beat::game::DelayTest;
using insert_beat::game::find_delay_correction;
using insert_beat::game::seconds_between_clicks;

namespace {

// 16 presses that are not perfect, around the time `middle`. The two in the
// middle of them are 1 ms before and after it.
std::array<double, 16> presses_near(double middle) {
    std::array<double, 16> presses{
        0.012, -0.03, 0.001,  -0.001, 0.02,  -0.008, 0.04,  -0.015,
        0.005, 0.03,  -0.004, -0.022, 0.009, -0.05,  0.016, -0.011,
    };
    for (double& press : presses) {
        press += middle;
    }
    return presses;
}

} // namespace

TEST_CASE("late presses give a longer delay, and early presses a shorter one") {
    const DelayTest late{.device_delay = 0.03, .output_delay = 0.03, .presses = presses_near(0.22)};
    CHECK(find_delay_correction(late) == 220);
    const DelayTest early{.device_delay = 0.2, .output_delay = 0.2, .presses = presses_near(-0.06)};
    CHECK(find_delay_correction(early) == -60);
}

TEST_CASE("a new test adds to the correction that was active in it") {
    const DelayTest better{
        .device_delay = 0.03,
        .output_delay = 0.25,
        .presses = presses_near(0.01),
    };
    CHECK(find_delay_correction(better) == 230);
    const DelayTest wrong{.device_delay = 0.03, .output_delay = 0.4, .presses = presses_near(-0.3)};
    CHECK(find_delay_correction(wrong) == 70);
}

TEST_CASE("the result is the average of the two presses in the middle") {
    DelayTest test;
    test.presses = {
        0.10, 0.10, 0.10, 0.10, 0.10, 0.10, 0.10, 0.10,
        0.14, 0.14, 0.14, 0.14, 0.14, 0.14, 0.14, 0.14,
    };
    CHECK(find_delay_correction(test) == 120);
}

TEST_CASE("a few wild presses do not change the result") {
    DelayTest test{.device_delay = 0.03, .output_delay = 0.03, .presses = presses_near(0.1)};
    test.presses.at(0) = 0.4;
    test.presses.at(4) = 0.39;
    test.presses.at(6) = 0.38;
    test.presses.at(9) = 0.37;
    CHECK(find_delay_correction(test) == 100);
}

// The values are in the middle half: the 5th to the 12th of the sorted presses.
TEST_CASE("presses that agree with nothing give no result") {
    DelayTest test;
    test.presses = {
        -0.38, -0.31, -0.29, -0.2, -0.17, -0.11, -0.06, -0.01,
        0.02,  0.08,  0.13,  0.18, 0.24,  0.27,  0.33,  0.39,
    };
    CHECK(!find_delay_correction(test));
    test.presses = {
        -0.1, -0.1, -0.1, -0.1, 0.0, 0.0, 0.0, 0.0, 0.14, 0.14, 0.14, 0.14, 0.4, 0.4, 0.4, 0.4,
    };
    CHECK(find_delay_correction(test) == 70);
    test.presses = {
        -0.1, -0.1, -0.1, -0.1, 0.0, 0.0, 0.0, 0.0, 0.16, 0.16, 0.16, 0.16, 0.4, 0.4, 0.4, 0.4,
    };
    CHECK(!find_delay_correction(test));
}

// The clicks are 0.8 seconds apart. A press 0.41 s after a click is also 0.39 s
// before the next one.
TEST_CASE("a delay of half the time between two clicks gives a result") {
    DelayTest test;
    test.presses = {
        0.39,  0.38,  -0.39, 0.37,  -0.38, 0.4,  -0.4,  0.39,
        -0.37, -0.39, 0.38,  -0.38, 0.36,  0.39, -0.36, -0.4,
    };
    CHECK(find_delay_correction(test) == 400);
}

TEST_CASE("the result does not depend on the correction that was active in the test") {
    constexpr double device_delay = 0.03;
    for (const int right : {-20, 0, 70, 220, 390, 550}) {
        for (const double active : {0.0, 0.03, 0.42, 0.8, 1.0}) {
            // The nearest click for a player who hears the sound `right` later.
            const double late =
                std::remainder(device_delay + (0.001 * right) - active, seconds_between_clicks);
            const DelayTest test{
                .device_delay = device_delay,
                .output_delay = active,
                .presses = presses_near(late),
            };
            CHECK(find_delay_correction(test) == right);
        }
    }
}

TEST_CASE("the delay of the device and the correction together stay between 0 and 1 second") {
    const DelayTest too_early{
        .device_delay = 0.03,
        .output_delay = 0.03,
        .presses = presses_near(-0.1),
    };
    CHECK(find_delay_correction(too_early) == -30);
    const DelayTest too_late{
        .device_delay = 0.6,
        .output_delay = 0.9,
        .presses = presses_near(0.2),
    };
    CHECK(find_delay_correction(too_late) == 400);
}
