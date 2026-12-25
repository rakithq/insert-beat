// Reads a number from a text, for example from a saved file.
#pragma once

#include <charconv>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>

namespace insert_beat::game {

// Reads a whole number that is the full text.
template <class Number> std::optional<Number> read_number(std::string_view text) {
    Number number{};
    const char* const begin = std::to_address(text.begin());
    const char* const end = begin + text.size();
    const std::from_chars_result result = std::from_chars(begin, end, number);
    return result.ec == std::errc{} && result.ptr == end ? std::optional(number) : std::nullopt;
}

} // namespace insert_beat::game
