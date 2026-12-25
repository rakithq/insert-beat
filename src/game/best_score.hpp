// The best score that the game keeps from one start to the next.
#pragma once

#include <string>
#include <string_view>

namespace insert_beat::game {

// The text of the file of the best score.
[[nodiscard]] std::string write_best_score(int score);

// Reads the text of the file. Gives 0, which is no best score, when the text is damaged,
// also when only its end is lost.
[[nodiscard]] int read_best_score(std::string_view text);

} // namespace insert_beat::game
