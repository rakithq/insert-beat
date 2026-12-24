// The settings that the game keeps from one start to the next.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace insert_beat::game {

// How near a card must be to the beat.
enum class BeatLevel : std::uint8_t { normal, wide, always };

struct Settings {
    // The milliseconds that the sound needs more than the audio device tells.
    // The sound delay test finds it.
    int delay_correction = 0;
    BeatLevel beat_level = BeatLevel::normal;

    [[nodiscard]] bool operator==(const Settings&) const = default;
};

// The text of the settings file.
[[nodiscard]] std::string write_settings(const Settings& settings);

// Reads the text of a settings file. Gives nothing when the text is damaged,
// also when only its end is lost.
[[nodiscard]] std::optional<Settings> read_settings(std::string_view text);

} // namespace insert_beat::game
