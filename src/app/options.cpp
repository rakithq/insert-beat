#include "app/options.hpp"

#include <charconv>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace insert_beat::app {

std::optional<Options> read_options(std::span<const char* const> arguments) {
    if (arguments.empty()) {
        return Options{};
    }
    if (arguments.size() != 2) {
        return std::nullopt;
    }
    const std::string_view name = arguments[0];
    const std::string_view value = arguments[1];
    if (name == "--frames") {
        constexpr int most_frames = 100000;
        int frames = 0;
        const char* const begin = std::to_address(value.begin());
        const char* const end = begin + value.size();
        const std::from_chars_result result = std::from_chars(begin, end, frames);
        if (result.ec != std::errc{} || result.ptr != end || frames < 1 || frames > most_frames) {
            return std::nullopt;
        }
        return Options{.frames = frames, .screenshot = {}};
    }
    if (name == "--screenshot" && !value.empty()) {
        return Options{.frames = 0, .screenshot = std::string(value)};
    }
    return std::nullopt;
}

} // namespace insert_beat::app
