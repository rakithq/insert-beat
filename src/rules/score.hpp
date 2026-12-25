// The score of a game.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace insert_beat::rules {

// What gives points. The end screen shows the parts in this order.
enum class ScorePart : std::uint8_t {
    enemies,
    cards_on_beat,
    overdrives,
    // The health that the player has at the end.
    health,
    continues,
};

inline constexpr std::array<ScorePart, 5> score_parts{
    ScorePart::enemies, ScorePart::cards_on_beat, ScorePart::overdrives,
    ScorePart::health,  ScorePart::continues,
};

// The points for one of each part.
constexpr int points_for_one(ScorePart part) noexcept {
    constexpr std::array<int, score_parts.size()> points{1000, 10, 100, 20, -500};
    return points.at(static_cast<std::size_t>(part));
}

class Score {
  public:
    [[nodiscard]] constexpr int count(ScorePart part) const noexcept {
        return counts_.at(static_cast<std::size_t>(part));
    }
    constexpr void add(ScorePart part, int count) noexcept {
        counts_.at(static_cast<std::size_t>(part)) += count;
    }
    // Less than 0 for a part that costs points.
    [[nodiscard]] constexpr int points(ScorePart part) const noexcept {
        return count(part) * points_for_one(part);
    }
    // Never less than 0.
    [[nodiscard]] constexpr int total() const noexcept {
        int sum = 0;
        for (const ScorePart part : score_parts) {
            sum += points(part);
        }
        return std::max(sum, 0);
    }

  private:
    std::array<int, score_parts.size()> counts_{};
};

} // namespace insert_beat::rules
