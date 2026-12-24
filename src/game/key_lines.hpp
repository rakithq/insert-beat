// The lines of a text file that has "key = text" in each line.
#pragma once

#include <string_view>
#include <vector>

namespace insert_beat::game {

// The two texts have no spaces at their ends. They are parts of the file.
struct KeyLine {
    // The first line has the number 1.
    int number = 0;
    // Empty: the line is not "key = text".
    std::string_view key;
    std::string_view text;
};

// Leaves out empty lines, and lines that start with #, which are comments.
[[nodiscard]] std::vector<KeyLine> read_key_lines(std::string_view file);

} // namespace insert_beat::game
