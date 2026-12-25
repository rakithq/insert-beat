// The sounds, the music and its beat.
#pragma once

#include "game/settings.hpp"
#include "rakit_audio.h"
#include "rakit_audio_desktop.h"
#include "rules/fight.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace insert_beat::game {

struct AudioOptions {
    // The folder of the sound files (UTF-8).
    std::string folder;
    std::uint32_t sample_rate = 0;
    std::uint32_t channel_count = 0;
    // The clock of the input events. All zero: there is no beat.
    rkau_clock clock{};
    // Gets each problem.
    std::function<void(std::string_view)> log;
};

// All times are times of the clock in nanoseconds. The beat is always the one
// that the player hears, and not the one that the mixer makes.
class Audio {
  public:
    // Gives null, after a call of `log`, when a file does not load.
    [[nodiscard]] static std::unique_ptr<Audio> create(AudioOptions options);

    ~Audio() = default;
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;
    Audio(Audio&&) = delete;
    Audio& operator=(Audio&&) = delete;

    // Gives the sound to the audio device.
    [[nodiscard]] rkau_context* context() const noexcept { return context_.get(); }

    // Runs one frame. Gives false when it fails.
    [[nodiscard]] bool update(float delta_time);

    // The seconds from the mixer to the ear of the player, as the audio device
    // tells them.
    void set_device_delay(float seconds);
    // Nothing: there is no audio device.
    [[nodiscard]] std::optional<float> device_delay() const noexcept { return device_delay_; }
    // The same seconds with the correction of the player. It is never less than 0.
    [[nodiscard]] float output_delay() const noexcept { return output_delay_; }
    // The correction of the delay, and how near to the beat a press must be.
    void set_settings(const Settings& settings);
    // The seconds from a frame to the eye of the player.
    void set_picture_delay(float seconds) noexcept;

    // The time of the press that the UI gets next.
    void set_press_time(std::uint64_t time) noexcept { press_time_ = time; }
    // The seconds from the nearest beat to that press. Less than 0: it came before
    // the beat. Nothing: no music plays.
    [[nodiscard]] std::optional<double> press_from_beat() const;
    enum class Press : std::uint8_t {
        // Not near a beat, or no music plays.
        missed,
        // Near a beat that is not lit.
        on_dark_beat,
        on_beat,
    };
    // Tells if that press is as near to a lit beat as the beat level asks. The level
    // "always" needs no beat, so each press is on the beat, also with no music.
    [[nodiscard]] Press press_on(const rules::LitBeats& lit_beats) const;
    // True when the player must press near a beat.
    [[nodiscard]] bool needs_beat() const noexcept {
        return settings_.beat_level != BeatLevel::always;
    }

    struct Beat {
        // The place in the bar, from 0.
        std::size_t place = 0;
        // The part of the beat that is over, from 0 to 1.
        float fraction = 0.0F;
    };
    // The beat when the player sees this frame. Nothing: no music plays.
    [[nodiscard]] std::optional<Beat> beat() const;

    // The click of the sound delay test repeats until stop_music.
    void start_delay_test_music();
    // The music of a fight goes on by itself from its start to its end.
    void start_fight_music();
    // From the next bar on, the music is the one of an enemy that woke up.
    void wake_fight_music();
    // With `goes_on`, the calm music follows by itself. It plays until the next fight.
    void end_fight_music(bool goes_on);
    // The calm music with no fight before it. When it plays already, or follows by
    // itself, it goes on.
    void start_calm_music();
    void stop_music();
    // The number of layers over the drums, from 0 to 3.
    void set_layers(int layers);

    // A sound that can wait for the next quarter of a beat.
    struct Cue {
        rkau_instance sound = 0;
        // When the player hears its start. An estimate until the sound starts.
        std::uint64_t heard_at = 0;
        bool started = true;
        // It started, or starts, on a quarter of a beat. False: no music played.
        bool on_music = false;
    };
    // `event` is a name in events.toml.
    // NOLINTNEXTLINE(modernize-use-nodiscard): most sounds need no picture.
    Cue play(std::string_view event);
    // True when the mixer has started the sound. A new sound then waits for the
    // quarter after it.
    [[nodiscard]] bool has_started(Cue& cue) const;
    // True from the time on at which the player hears the start of the sound.
    [[nodiscard]] bool is_heard(Cue& cue) const;

  private:
    struct Destroy {
        void operator()(rkau_context* context) const noexcept { rkau_context_destroy(context); }
        void operator()(rkau_desktop_files* files) const noexcept {
            rkau_desktop_files_destroy(files);
        }
    };

    explicit Audio(AudioOptions options);

    [[nodiscard]] bool load();
    [[nodiscard]] bool find_music();
    void update_output_delay();
    // 0: the start of the piece.
    void play_section(rkau_music_id music, rkau_music_section_id section);
    [[nodiscard]] std::uint64_t now() const;
    // Nothing when no music plays at that time.
    [[nodiscard]] std::optional<rkau_music_beat> beat_at(std::uint64_t time) const;
    [[nodiscard]] bool fail(std::string_view problem) const;

    AudioOptions options_;
    // The context uses the files until it is destroyed, so the files come first.
    std::unique_ptr<rkau_desktop_files, Destroy> files_;
    std::unique_ptr<rkau_context, Destroy> context_;
    rkau_music_id delay_test_ = 0;
    rkau_music_id fight_ = 0;
    rkau_music_section_id fill_ = 0;
    rkau_music_section_id awake_ = 0;
    rkau_music_section_id end_ = 0;
    rkau_music_section_id end_to_calm_ = 0;
    rkau_music_section_id calm_ = 0;
    rkau_param_id lamps_ = 0;
    Settings settings_;
    std::optional<float> device_delay_;
    float output_delay_ = 0.0F;
    std::uint64_t picture_delay_ = 0;
    std::uint64_t press_time_ = 0;
};

} // namespace insert_beat::game
