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
    constexpr std::string_view mark = "{}";
    std::string text(find(key).value_or(key));
    for (const int number : numbers) {
        const std::size_t place = text.find(mark);
        if (place == std::string::npos) {
            break;
        }
        text.replace(place, mark.size(), std::to_string(number));
    }
    return text;
}

} // namespace insert_beat::game
