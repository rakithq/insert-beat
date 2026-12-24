// The result of the sound delay test.
#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace insert_beat::game {

// The longest time from the mixer to the ear that the game can correct, in
// seconds.
constexpr double most_output_delay = 1.0;

// The text and the lamps of the test have the same number.
constexpr std::size_t presses_in_delay_test = 16;

// The music of the test has the same time: 75 beats in a minute.
constexpr double seconds_between_clicks = 0.8;

struct DelayTest {
    // The delay that the audio device tells, in seconds.
    double device_delay = 0.0;
    // The delay that the beat had in the test, in seconds.
    double output_delay = 0.0;
    // For each press, the seconds from the nearest beat with that delay. Less
    // than 0: before the beat.
    std::array<double, presses_in_delay_test> presses{};
};

// The milliseconds to add to the delay of the device, so that the beat is the
// one that the player hears. Less than 0: the player hears it sooner than the
// device tells. Nothing: the presses do not agree with each other. The result does
// not depend on the correction that the game had in the test, so a new test
// repairs each old one.
[[nodiscard]] std::optional<int> find_delay_correction(DelayTest test) noexcept;

} // namespace insert_beat::game
