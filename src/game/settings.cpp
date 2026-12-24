#include "game/settings.hpp"

#include "game/key_lines.hpp"
#include "game/sound_delay.hpp"

#include <charconv>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace insert_beat::game {

namespace {

// These names are in the files of the players, so they must stay the same.
constexpr std::string_view correction_key = "delay_correction_ms";
constexpr std::string_view level_key = "beat_level";

std::string_view name_of(BeatLevel level) noexcept {
    switch (level) {
    case BeatLevel::normal:
        return "normal";
    case BeatLevel::wide:
        return "wide";
    case BeatLevel::always:
        return "always";
    }
    return "";
}

std::optional<int> read_correction(std::string_view text) {
    constexpr int most = static_cast<int>(most_output_delay * 1000.0);
    int number = 0;
    const char* const begin = std::to_address(text.begin());
    const char* const end = begin + text.size();
    const std::from_chars_result result = std::from_chars(begin, end, number);
    const bool valid =
        result.ec == std::errc{} && result.ptr == end && number >= -most && number <= most;
    return valid ? std::optional(number) : std::nullopt;
}

std::optional<BeatLevel> read_level(std::string_view text) {
    for (const BeatLevel level : {BeatLevel::normal, BeatLevel::wide, BeatLevel::always}) {
        if (text == name_of(level)) {
            return level;
        }
    }
    return std::nullopt;
}

} // namespace

std::string write_settings(const Settings& settings) {
    // The number is not in the last line: a file that lost its end must not give
    // a part of the number.
    return std::format("# The settings of Insert Beat.\n{} = {}\n{} = {}\n", correction_key,
                       settings.delay_correction, level_key, name_of(settings.beat_level));
}

std::optional<Settings> read_settings(std::string_view text) {
    std::optional<int> correction;
    std::optional<BeatLevel> level;
    for (const KeyLine& line : read_key_lines(text)) {
        const bool twice =
            (line.key == correction_key && correction) || (line.key == level_key && level);
        if (line.key.empty() || twice) {
            return std::nullopt;
        }
        // Another key can come from a newer game.
        if (line.key == correction_key) {
            correction = read_correction(line.text);
        } else if (line.key == level_key) {
            level = read_level(line.text);
        }
    }
    if (!correction || !level) {
        return std::nullopt;
    }
    return Settings{.delay_correction = *correction, .beat_level = *level};
}

} // namespace insert_beat::game
