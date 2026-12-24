#include "game/key_lines.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace insert_beat::game {

namespace {

// Takes the spaces away at both ends. The \r is there when a line ends as on
// Windows.
std::string_view trim(std::string_view text) {
    constexpr std::string_view spaces = " \t\r";
    const std::size_t first = std::min(text.find_first_not_of(spaces), text.size());
    text.remove_prefix(first);
    return text.substr(0, text.find_last_not_of(spaces) + 1);
}

} // namespace

std::vector<KeyLine> read_key_lines(std::string_view file) {
    std::vector<KeyLine> lines;
    for (int number = 1; !file.empty(); ++number) {
        const std::size_t end = std::min(file.find('\n'), file.size());
        const std::string_view line = trim(file.substr(0, end));
        file.remove_prefix(std::min(end + 1, file.size()));
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) {
            lines.push_back({.number = number, .key = {}, .text = line});
        } else {
            lines.push_back({
                .number = number,
                .key = trim(line.substr(0, equals)),
                .text = trim(line.substr(equals + 1)),
            });
        }
    }
    return lines;
}

} // namespace insert_beat::game
