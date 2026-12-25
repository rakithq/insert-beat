#include "game/audio.hpp"

#include "game/library_host.hpp"
#include "game/settings.hpp"
#include "game/sound_delay.hpp"
#include "rakit_audio.h"
#include "rakit_audio_desktop.h"
#include "rules/fight.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace insert_beat::game {

namespace {

constexpr double nanoseconds = 1e9;

static_assert(static_cast<float>(most_output_delay) == RKAU_MAX_OUTPUT_DELAY);

std::uint64_t to_nanoseconds(double seconds) {
    return static_cast<std::uint64_t>(std::llround(std::max(seconds, 0.0) * nanoseconds));
}

// The most seconds from a beat to a press on the beat. Nothing: each press is on
// the beat.
std::optional<double> most_seconds_from_beat(BeatLevel level) noexcept {
    constexpr double normal = 0.1;
    constexpr double wide = 0.16;
    switch (level) {
    case BeatLevel::normal:
        return normal;
    case BeatLevel::wide:
        return wide;
    case BeatLevel::always:
        break;
    }
    return std::nullopt;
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
    constexpr std::string_view delay_test = "delay_test";
    constexpr std::string_view fight = "fight";
    constexpr std::string_view lamps = "lamps";
    bool found =
        rkau_music_find(context(), delay_test.data(), delay_test.size(), &delay_test_) == RKAU_OK &&
        rkau_music_find(context(), fight.data(), fight.size(), &fight_) == RKAU_OK &&
        rkau_param_find(context(), lamps.data(), lamps.size(), &lamps_) == RKAU_OK;
    const auto find_section = [&](std::string_view name, rkau_music_section_id& section) {
        found = found && rkau_music_find_section(context(), fight_, name.data(), name.size(),
                                                 &section) == RKAU_OK;
    };
    find_section("fill", fill_);
    find_section("battle_awake", awake_);
    find_section("end", end_);
    find_section("end_to_calm", end_to_calm_);
    find_section("calm", calm_);
    return found || fail("cannot find the music");
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
bool Audio::update(float delta_time) {
    return rkau_context_update(context(), delta_time) == RKAU_OK;
}

void Audio::set_device_delay(float seconds) {
    device_delay_ = seconds;
    update_output_delay();
}

void Audio::set_settings(const Settings& settings) {
    settings_ = settings;
    update_output_delay();
}

void Audio::update_output_delay() {
    constexpr float seconds_in_a_millisecond = 0.001F;
    const float correction =
        static_cast<float>(settings_.delay_correction) * seconds_in_a_millisecond;
    const float seconds =
        std::clamp(device_delay_.value_or(0.0F) + correction, 0.0F, RKAU_MAX_OUTPUT_DELAY);
    if (rkau_context_set_output_delay(context(), seconds) == RKAU_OK) {
        output_delay_ = seconds;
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

std::optional<double> Audio::press_from_beat() const {
    const std::optional<rkau_music_beat> beat = beat_at(press_time_);
    return beat ? std::optional(beat->seconds_from_beat) : std::nullopt;
}

Audio::Press Audio::press_on(const rules::LitBeats& lit_beats) const {
    const std::optional<double> most_seconds = most_seconds_from_beat(settings_.beat_level);
    if (!most_seconds) {
        return Press::on_beat;
    }
    const std::optional<rkau_music_beat> beat = beat_at(press_time_);
    if (!beat || std::abs(beat->seconds_from_beat) > *most_seconds) {
        return Press::missed;
    }
    // The library counts from 1. A press before a beat belongs to that beat, and
    // after the last beat of a bar comes the first one of the next bar.
    const std::size_t nearest = beat->beat - 1 + (beat->seconds_from_beat < 0.0 ? 1U : 0U);
    return lit_beats.at(nearest % lit_beats.size()) ? Press::on_beat : Press::on_dark_beat;
}

std::optional<Audio::Beat> Audio::beat() const {
    const std::optional<rkau_music_beat> beat = beat_at(now() + picture_delay_);
    if (!beat) {
        return std::nullopt;
    }
    return Beat{.place = beat->beat - 1, .fraction = beat->beat_fraction};
}

// NOLINTNEXTLINE(readability-make-member-function-const): it changes the sound.
void Audio::play_section(rkau_music_id music, rkau_music_section_id section) {
    // With no audio device nothing takes the sounds, so there can be no room.
    const rkau_result result = rkau_music_play(context(), music, section);
    if (result != RKAU_OK && result != RKAU_ERROR_POOL_FULL) {
        options_.log("cannot play the music");
    }
}

void Audio::start_delay_test_music() {
    play_section(delay_test_, 0);
}

void Audio::start_fight_music() {
    set_layers(0);
    play_section(fight_, fill_);
}

void Audio::wake_fight_music() {
    play_section(fight_, awake_);
}

void Audio::end_fight_music(bool goes_on) {
    play_section(fight_, goes_on ? end_to_calm_ : end_);
}

void Audio::start_calm_music() {
    const std::optional<rkau_music_beat> beat = beat_at(now());
    const auto is_calm = [this](rkau_music_section_id section) {
        return section == calm_ || section == end_to_calm_;
    };
    if (!beat || !(is_calm(beat->section) || is_calm(beat->next_section))) {
        play_section(fight_, calm_);
    }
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
    if (rkau_music_set_param(context(), fight_, lamps_, static_cast<float>(layers)) != RKAU_OK) {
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
        cue.heard_at = now() + to_nanoseconds(static_cast<double>(output_delay_) + most_seconds);
        cue.started = false;
        cue.on_music = true;
    }
    return cue;
}

bool Audio::has_started(Cue& cue) const {
    if (!cue.started) {
        double position = 0.0;
        if (rkau_instance_get_play_position(context(), cue.sound, &position) != RKAU_OK) {
            // The sound is over.
            cue.heard_at = now();
            cue.started = true;
        } else if (position > 0.0) {
            // The mixer makes the sound in blocks, so this time is some
            // milliseconds wrong. But events.toml starts the sound on a quarter of
            // a beat.
            const std::uint64_t start = now() + to_nanoseconds(static_cast<double>(output_delay_)) -
                                        to_nanoseconds(position);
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
    return cue.started;
}

bool Audio::is_heard(Cue& cue) const {
    // This finds the time. Before the start, the time is an estimate.
    static_cast<void>(has_started(cue));
    return now() >= cue.heard_at;
}

bool Audio::fail(std::string_view problem) const {
    options_.log(problem);
    return false;
}

} // namespace insert_beat::game
