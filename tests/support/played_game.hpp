// The real game with its sound. The test is the audio device and has the clock,
// so each run gives the same result.
#pragma once

#include "game/game.hpp"
#include "game/settings.hpp"
#include "rakit_audio.h"
#include "rakit_audio_debug.h"
#include "rakit_test.hpp"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace insert_beat::test {

struct PlayedGameOptions {
    // The seconds from a call for sound to the ear of the player.
    double output_delay = 0.03;
    // The delay that the device tells. Nothing: the right one.
    std::optional<double> reported_delay = std::nullopt;
    std::optional<Settings> settings = Settings{};
    bool start_with_fight = true;
    std::optional<game::FirstScreen> first_screen = std::nullopt;
    std::uint64_t seed = 7;
    // The cards of the player in this order. Empty: the start pack, mixed.
    // NOLINTNEXTLINE(readability-redundant-member-init): GCC warns without it.
    std::vector<std::string_view> cards{};
    const rules::Enemy* enemy = nullptr;
};

class PlayedGame {
  public:
    static constexpr int sample_rate = 48000;
    static constexpr int frame_samples = 800;
    static constexpr double frame_seconds = 1.0 / 60.0;
    static constexpr std::uint64_t start_of_clock = 5'000'000'000;

    explicit PlayedGame(const PlayedGameOptions& options = {})
        : game({
              .seed = options.seed,
              .start_with_fight = options.start_with_fight,
              .first_screen = options.first_screen,
              .clock = {.user_data = this, .now = read_clock},
              .settings = options.settings,
              .cards = options.cards,
              .enemy = options.enemy,
          }),
          output_delay_(options.output_delay) {
        if (game.game != nullptr) {
            game.game->set_device_delay(
                static_cast<float>(options.reported_delay.value_or(options.output_delay)));
            CHECK(game.update());
        }
    }
    ~PlayedGame() = default;
    PlayedGame(const PlayedGame&) = delete;
    PlayedGame& operator=(const PlayedGame&) = delete;
    PlayedGame(PlayedGame&&) = delete;
    PlayedGame& operator=(PlayedGame&&) = delete;

    // The time that the clock of the game has at this time of the test.
    static std::uint64_t clock_time(double time) {
        return start_of_clock + static_cast<std::uint64_t>(std::llround(time * 1e9));
    }

    // The seconds since the start of the test.
    [[nodiscard]] double now() const {
        return static_cast<double>(blocks_) * frame_samples / sample_rate;
    }

    // The next frame: the device asks for sound, and then the game runs.
    void run_frame() {
        take_sound();
        CHECK(game.update());
    }

    // A frame in which the device takes no sound.
    void run_silent_frame() {
        ++blocks_;
        CHECK(game.update());
    }

    void run_to(double time) {
        while (now() < time) {
            run_frame();
        }
    }
    void run(double seconds) { run_to(now() + seconds); }

    // Goes on with 10 frames in a second, for a time in which the test looks at
    // nothing. A debug build with all frames is slow. It can be up to one of
    // these frames longer.
    void skip(double seconds) {
        constexpr int blocks = 6;
        const double end = now() + seconds;
        while (now() < end) {
            for (int block = 0; block < blocks; ++block) {
                take_sound();
            }
            CHECK(game.game->update(1280.0F, 720.0F, static_cast<float>(blocks * frame_seconds)));
        }
    }

    // The player presses the element at this time, between two frames. The game
    // gets the press in the next frame.
    void press_at(double time, std::string_view id) {
        constexpr double longest_frame = 0.1;
        skip(time - now() - (2.0 * longest_frame));
        run_to(time - frame_seconds);
        take_sound();
        press_before_now(time, id);
        CHECK(game.update());
    }

    // A press of the frame that runs now.
    void press_before_now(double time, std::string_view id) const {
        CHECK(time <= now() + 1e-9);
        game.game->set_press_time(clock_time(time));
        game.click(id);
    }

    // The device asks for the sound of one frame. Then the time of the frame
    // is over.
    void take_sound() {
        const std::size_t old_size = sound_.size();
        sound_.resize(old_size + (std::size_t{2} * frame_samples));
        CHECK(rkau_context_render(game.game->audio(), sound_.data() + old_size, frame_samples) ==
              RKAU_OK);
        ++blocks_;
    }

    // The next calls of first_beat look only at the sound from now on.
    void listen_from_now() { listen_from_ = sound_.size(); }

    // The time at which the player hears the first beat of the first music. It
    // comes from the sound itself, and not from the beat of the library.
    [[nodiscard]] double first_beat() const { return heard_time(first_sound()); }
    // The time of a beat, also of a part of a beat.
    [[nodiscard]] double beat(double number) const {
        return first_beat() + (number * seconds_in_a_beat);
    }
    static constexpr double seconds_in_a_beat = 0.5;

    // The first sample that is louder than silence.
    [[nodiscard]] std::size_t first_sound() const {
        constexpr float silence = 0.01F;
        const auto first =
            std::find_if(sound_.begin() + static_cast<std::ptrdiff_t>(listen_from_), sound_.end(),
                         [](float sample) { return std::abs(sample) > silence; });
        return static_cast<std::size_t>(first - sound_.begin()) / 2;
    }

    // When the player hears this sample.
    [[nodiscard]] double heard_time(std::size_t sample) const {
        return (static_cast<double>(sample) / sample_rate) + output_delay_;
    }

    // The next beat that is at least 0.15 seconds away: time to choose a card.
    [[nodiscard]] double next_beat() const {
        const double beats = (now() + 0.15 - first_beat()) / seconds_in_a_beat;
        return beat(std::ceil(beats));
    }

    // Plays the card with two presses. The second one is on the beat, or in the
    // middle between two beats.
    void play_card(std::string_view id, bool on_beat) {
        const double time = next_beat() + (on_beat ? 0.0 : seconds_in_a_beat / 2.0);
        press_at(now() + frame_seconds, id);
        press_at(time, id);
    }

    // The section of the music that the player hears, or empty.
    [[nodiscard]] std::string section() const {
        rkau_music_beat beat{};
        beat.struct_size = sizeof(beat);
        CHECK(rkau_music_get_beat(game.game->audio(), clock_time(now()), &beat) == RKAU_OK);
        rkau_music_id music = 0;
        CHECK(rkau_music_find(game.game->audio(), "fight", 5, &music) == RKAU_OK);
        for (const std::string_view name :
             {"fill", "battle", "battle_awake", "end", "end_to_calm", "calm"}) {
            rkau_music_section_id id = 0;
            CHECK(rkau_music_find_section(game.game->audio(), music, name.data(), name.size(),
                                          &id) == RKAU_OK);
            if (beat.is_playing != 0 && beat.section == id) {
                return std::string(name);
            }
        }
        return {};
    }

    // The loudness of each layer of a piece of music, in dB. Silent layers are not
    // in it.
    [[nodiscard]] std::vector<float> layers(std::string_view music = "fight") const {
        std::array<rkau_debug_voice, 64> voices{};
        voices.front().struct_size = sizeof(rkau_debug_voice);
        std::uint32_t count = 0;
        CHECK(rkau_debug_get_voices(game.game->audio(), voices.data(),
                                    static_cast<std::uint32_t>(voices.size()), &count) == RKAU_OK);
        constexpr float silence = -40.0F;
        std::vector<float> loudness;
        for (const rkau_debug_voice& voice : voices) {
            if (std::string_view(voice.event_name, voice.event_name_length) == music &&
                voice.loudness_db > silence) {
                loudness.push_back(voice.loudness_db);
            }
        }
        return loudness;
    }

    // All samples since the start, for two speakers.
    [[nodiscard]] const std::vector<float>& sound() const { return sound_; }

    // NOLINTBEGIN(misc-non-private-member-variables-in-classes): tests look at it.
    // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes): the same.
    TestGame game;
    // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes)
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    static std::uint64_t read_clock(void* user_data) {
        return clock_time(static_cast<const PlayedGame*>(user_data)->now());
    }

    double output_delay_;
    std::int64_t blocks_ = 0;
    std::vector<float> sound_;
    std::size_t listen_from_ = 0;
};

} // namespace insert_beat::test
