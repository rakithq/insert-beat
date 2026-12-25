#include "game/best_score.hpp"

#include "game/key_lines.hpp"
#include "game/read_number.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <string_view>

namespace insert_beat::game {

namespace {

// The name is in the files of the players, so it must stay the same.
constexpr std::string_view score_key = "best_score";

} // namespace

std::string write_best_score(int score) {
    return std::format("# The best score of Insert Beat.\n{} = {}\n", score_key, score);
}

int read_best_score(std::string_view text) {
    // Without the end of its line, the number can be only a part of the number.
    if (!text.ends_with('\n')) {
        return 0;
    }
    int score = 0;
    for (const KeyLine& line : read_key_lines(text)) {
        const bool twice = line.key == score_key && score != 0;
        if (line.key.empty() || twice) {
            return 0;
        }
        // Another key can come from a newer game.
        if (line.key == score_key) {
            score = std::max(read_number<int>(line.text).value_or(0), 0);
        }
    }
    return score;
}

} // namespace insert_beat::game
