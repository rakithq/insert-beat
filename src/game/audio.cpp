#include "game/audio.hpp"

#include "game/library_host.hpp"
#include "rakit_audio.h"
#include "rakit_audio_desktop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace insert_beat::game {

namespace {

constexpr double nanoseconds = 1e9;

std::uint64_t to_nanoseconds(double seconds) {
    return static_cast<std::uint64_t>(std::llround(std::max(seconds, 0.0) * nanoseconds));
}

} // namespace

Audio::Audio(AudioOptions options) : options_(std::move(options)) {}

std::unique_ptr<Audio> Audio::create(AudioOptions options) {
    std::unique_ptr<Audio> audio(new Audio(std::move(options)));
    return audio->load() && audio->find_music() ? std::move(audio) : nullptr;
}

bool Audio::load() {
    rkau_desktop_files* files = nullptr;
    if (rkau_desktop_files_create(options_.folder.data(), options_.folder.size(), &files) !=
        RKAU_OK) {
        return fail("cannot make the audio files interface");
    }
    files_.reset(files);

    rkau_context_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.version = RKAU_VERSION;
    desc.sample_rate = options_.sample_rate;
    desc.channel_count = options_.channel_count;
    desc.allocator.allocate = allocate;
    desc.allocator.deallocate = deallocate;
    desc.diagnostics.user_data = &options_.log;
    desc.diagnostics.report = report;
    desc.clock = options_.clock;
    rkau_context* context = nullptr;
    if (rkau_desktop_files_get_interface(files, &desc.files) != RKAU_OK ||
        rkau_context_create(&desc, &context) != RKAU_OK) {
        return fail("cannot make the audio context");
    }
    context_.reset(context);

    // The events name the buses of the mix, so the mix comes first.
    constexpr std::string_view mix = "mix.toml";
    constexpr std::string_view events = "events.toml";
    if (rkau_mix_load(context, mix.data(), mix.size()) != RKAU_OK) {
        return fail("cannot load the mix");
    }
    if (rkau_event_file_load(context, events.data(), events.size()) != RKAU_OK) {
        return fail("cannot load the sound events");
    }
    return true;
}

bool Audio::find_music() {
    constexpr std::string_view music = "fight";
    constexpr std::string_view fill = "fill";
    constexpr std::string_view end = "end";
    constexpr std::string_view lamps = "lamps";
    const bool found =
        rkau_music_find(context(), music.data(), music.size(), &music_) == RKAU_OK &&
        rkau_music_find_section(context(), music_, fill.data(), fill.size(), &fill_) == RKAU_OK &&
        rkau_music_find_section(context(), music_, end.data(), end.size(), &end_) == RKAU_OK &&
        rkau_param_find(context(), lamps.data(), lamps.size(), &lamps_) == RKAU_OK;
    return found || fail("cannot find the music of the fight");
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
bool Audio::update(float delta_time) {
    return rkau_context_update(context(), delta_time) == RKAU_OK;
}

void Audio::set_output_delay(float seconds) {
    if (rkau_context_set_output_delay(context(), seconds) == RKAU_OK) {
        output_delay_ = to_nanoseconds(static_cast<double>(seconds));
    }
}

void Audio::set_picture_delay(float seconds) noexcept {
    picture_delay_ = to_nanoseconds(static_cast<double>(seconds));
}

std::uint64_t Audio::now() const {
    return options_.clock.now == nullptr ? 0 : options_.clock.now(options_.clock.user_data);
}

std::optional<rkau_music_beat> Audio::beat_at(std::uint64_t time) const {
    rkau_music_beat beat{};
    beat.struct_size = sizeof(beat);
    if (rkau_music_get_beat(context(), time, &beat) != RKAU_OK || beat.is_playing == 0) {
        return std::nullopt;
    }
    return beat;
}

bool Audio::pressed_on_beat() const {
    constexpr double most_seconds = 0.1;
    const std::optional<rkau_music_beat> beat = beat_at(press_time_);
    return beat && std::abs(beat->seconds_from_beat) <= most_seconds;
}

std::optional<float> Audio::beat_fraction() const {
    const std::optional<rkau_music_beat> beat = beat_at(now() + picture_delay_);
    return beat ? std::optional(beat->beat_fraction) : std::nullopt;
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
void Audio::play_section(rkau_music_section_id section) {
    // With no audio device nothing takes the sounds, so there can be no room.
    const rkau_result result = rkau_music_play(context(), music_, section);
    if (result != RKAU_OK && result != RKAU_ERROR_POOL_FULL) {
        options_.log("cannot play the music");
    }
}

void Audio::start_fight_music() {
    set_layers(0);
    play_section(fill_);
}

void Audio::end_fight_music() {
    play_section(end_);
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
void Audio::stop_music() {
    constexpr float fade = 0.5F;
    if (rkau_music_stop(context(), fade) != RKAU_OK) {
        options_.log("cannot stop the music");
    }
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
void Audio::set_layers(int layers) {
    if (rkau_music_set_param(context(), music_, lamps_, static_cast<float>(layers)) != RKAU_OK) {
        options_.log("cannot change the layers of the music");
    }
}

Audio::Cue Audio::play(std::string_view event) {
    Cue cue;
    rkau_event_id id = 0;
    rkau_result result = rkau_event_find(context(), event.data(), event.size(), &id);
    if (result == RKAU_OK) {
        result = rkau_event_play(context(), id, &cue.sound);
    }
    // With no audio device no sound ends, so the pool gets full. The player
    // hears nothing there, so a sound that does not start is no problem.
    if (result != RKAU_OK) {
        if (result != RKAU_ERROR_POOL_FULL) {
            options_.log(std::format("cannot play the sound {}", event));
        }
        return cue;
    }
    if (beat_at(now())) {
        // The longest time that a sound waits, when the device takes no sound
        // any more.
        constexpr double most_seconds = 1.0;
        cue.heard_at = now() + output_delay_ + to_nanoseconds(most_seconds);
        cue.started = false;
    }
    return cue;
}

bool Audio::is_heard(Cue& cue) const {
    if (!cue.started) {
        double position = 0.0;
        if (rkau_instance_get_play_position(context(), cue.sound, &position) != RKAU_OK) {
            // The sound is over.
            return true;
        }
        if (position > 0.0) {
            // The mixer makes the sound in blocks, so this time is some
            // milliseconds wrong. But events.toml starts the sound on a quarter of
            // a beat.
            const std::uint64_t start = now() + output_delay_ - to_nanoseconds(position);
            cue.heard_at = start;
            cue.started = true;
            if (const std::optional<rkau_music_beat> beat = beat_at(start)) {
                constexpr double quarters = 4.0;
                constexpr double seconds_in_a_minute = 60.0;
                const double place = static_cast<double>(beat->beat_fraction) * quarters;
                const double to_quarter =
                    (std::round(place) - place) / quarters * seconds_in_a_minute / beat->bpm;
                cue.heard_at =
                    start + static_cast<std::uint64_t>(std::llround(to_quarter * nanoseconds));
            }
        }
    }
    return now() >= cue.heard_at;
}

bool Audio::fail(std::string_view problem) const {
    options_.log(problem);
    return false;
}

} // namespace insert_beat::game
