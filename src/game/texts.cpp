#include "game/texts.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>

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

Texts::Texts(std::string_view file, const Log& log) {
    for (int number = 1; !file.empty(); ++number) {
        const std::size_t end = std::min(file.find('\n'), file.size());
        const std::string_view line = trim(file.substr(0, end));
        file.remove_prefix(std::min(end + 1, file.size()));
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        const std::size_t equals = line.find('=');
        const std::string_view key = trim(line.substr(0, equals));
        if (equals == std::string_view::npos || key.empty()) {
            log(std::format("language file, line {}: this is not \"key = text\"", number));
        } else if (!texts_.emplace(key, trim(line.substr(equals + 1))).second) {
            log(std::format("language file, line {}: the key {} comes twice", number, key));
        }
    }
}

std::optional<std::string_view> Texts::find(std::string_view key) const {
    const auto found = texts_.find(key);
    return found == texts_.end() ? std::nullopt : std::optional<std::string_view>(found->second);
}

std::string Texts::fill(std::string_view key, std::span<const int> numbers) const {
    constexpr std::string_view mark = "{}";
    std::string text(find(key).value_or(key));
    std::size_t from = 0;
    for (const int number : numbers) {
        const std::size_t place = text.find(mark, from);
        if (place == std::string::npos) {
            break;
        }
        const std::string digits = std::to_string(number);
        text.replace(place, mark.size(), digits);
        from = place + digits.size();
    }
    return text;
}

} // namespace insert_beat::game
