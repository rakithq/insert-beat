#include "game/texts.hpp"

#include "game/key_lines.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace insert_beat::game {

Texts::Texts(std::string_view file, const Log& log) {
    for (const KeyLine& line : read_key_lines(file)) {
        if (line.key.empty()) {
            log(std::format("language file, line {}: this is not \"key = text\"", line.number));
        } else if (!texts_.emplace(line.key, line.text).second) {
            log(std::format("language file, line {}: the key {} comes twice", line.number,
                            line.key));
        }
    }
}

std::optional<std::string_view> Texts::find(std::string_view key) const {
    const auto found = texts_.find(key);
    return found == texts_.end() ? std::nullopt : std::optional<std::string_view>(found->second);
}

std::string Texts::fill(std::string_view key, std::span<const int> numbers) const {
    std::string_view text = find(key).value_or(key);
    std::string filled;
    // The number of the last {} mark.
    int number = 0;
    for (std::size_t open = text.find('{'); open != std::string_view::npos; open = text.find('{')) {
        const std::size_t close = text.find('}', open);
        if (close == std::string_view::npos) {
            break;
        }
        const std::string_view mark = text.substr(open + 1, close - open - 1);
        const std::size_t bar = mark.find('|');
        filled += text.substr(0, open);
        if (bar != std::string_view::npos) {
            filled += number == 1 ? mark.substr(0, bar) : mark.substr(bar + 1);
        } else if (mark.empty() && !numbers.empty()) {
            number = numbers.front();
            numbers = numbers.subspan(1);
            filled += std::to_string(number);
        } else {
            filled += text.substr(open, close + 1 - open);
        }
        text.remove_prefix(close + 1);
    }
    filled += text;
    return filled;
}

} // namespace insert_beat::game
