#include "app/options.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>

namespace insert_beat::app {

namespace {

// Reads a whole number that is the full text.
template <class Number> std::optional<Number> read_number(std::string_view text) {
    Number number{};
    const char* const begin = std::to_address(text.begin());
    const char* const end = begin + text.size();
    const std::from_chars_result result = std::from_chars(begin, end, number);
    return result.ec == std::errc{} && result.ptr == end ? std::optional(number) : std::nullopt;
}

// Puts the value of the option `name` into `options`. Gives false when the name
// or the value is wrong.
bool read_value(std::string_view name, std::string_view value, Options& options) {
    if (name == "--frames") {
        constexpr int most_frames = 100000;
        options.frames = read_number<int>(value).value_or(0);
        return options.frames >= 1 && options.frames <= most_frames;
    }
    if (name == "--screenshot") {
        options.screenshot = value;
        return !value.empty();
    }
    if (name == "--seed") {
        options.seed = read_number<std::uint64_t>(value);
        return options.seed.has_value();
    }
    return false;
}

} // namespace

std::optional<Options> read_options(std::span<const char* const> arguments) {
    Options options;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string_view name = arguments[index];
        if (name == "--fight") {
            options.fight = true;
            continue;
        }
        ++index;
        if (index == arguments.size() || !read_value(name, arguments[index], options)) {
            return std::nullopt;
        }
    }
    // A picture has no window, so it has no frames to count.
    if (options.frames != 0 && !options.screenshot.empty()) {
        return std::nullopt;
    }
    return options;
}

bool keeps_settings(const Options& options) noexcept {
    return options.frames == 0 && options.screenshot.empty();
}

} // namespace insert_beat::app
