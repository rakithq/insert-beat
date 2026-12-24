#include "game/sound_delay.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace insert_beat::game {

namespace {

// A press between two clicks is late for the first one and early for the second
// one. A player is a little early at most, but slow speakers can be very late.
// So the correction of a press starts at -0.2 seconds and ends before 0.6.
double fold(double correction) noexcept {
    constexpr double least = -0.2;
    const double clicks = std::floor((correction - least) / seconds_between_clicks);
    return correction - (clicks * seconds_between_clicks);
}

} // namespace

std::optional<int> find_delay_correction(DelayTest test) noexcept {
    // From here on, each press is its own correction.
    for (double& press : test.presses) {
        press = fold(test.output_delay + press - test.device_delay);
    }
    std::ranges::sort(test.presses);
    // The first and the last quarter of the presses do not count here.
    constexpr std::size_t quarter = presses_in_delay_test / 4;
    constexpr double most_spread = 0.15;
    if (test.presses[presses_in_delay_test - quarter - 1] - test.presses[quarter] > most_spread) {
        return std::nullopt;
    }
    constexpr std::size_t half = presses_in_delay_test / 2;
    // The average would follow a missed beat, and the middle does not.
    const double middle = (test.presses[half - 1] + test.presses[half]) / 2.0;
    const double output_delay = std::clamp(test.device_delay + middle, 0.0, most_output_delay);
    constexpr double milliseconds = 1000.0;
    return static_cast<int>(std::lround((output_delay - test.device_delay) * milliseconds));
}

} // namespace insert_beat::game
