// The screens and the sounds of the game.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "game/settings.hpp"
#include "game/texts.hpp"
#include "game/your_cards_screen.hpp"
#include "rakit_audio.h"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::game {

// The format of the sound when there is no audio device.
constexpr std::uint32_t default_sample_rate = 48000;
constexpr std::uint32_t default_channel_count = 2;

// The screen at the start of the program.
enum class FirstScreen : std::uint8_t {
    title,
    // With this one, no game tells the story.
    fight,
    // These show a place on the way through a game. They need a way, so an enemy in
    // GameOptions changes them to a fight. First three after a won fight: the player has
    // 38 health and 17 tokens.
    choose_card,
    prize_counter,
    your_cards,
    // After a lost fight against the dance machine.
    try_again,
    // The end of a won game.
    end,
    // The start of a new game.
    story,
};

struct GameOptions {
    // The folder of the assets (UTF-8), with a slash at the end.
    std::string assets_folder;
    // Makes the textures of the UI. All zero: the UI has no textures, for a
    // test that draws nothing.
    rkui_texture_interface textures{};
    // The format of the audio device.
    std::uint32_t sample_rate = default_sample_rate;
    std::uint32_t channel_count = default_channel_count;
    // The clock of the times of set_press_time. The audio device asks it for the
    // time too. All zero: there is no beat, and each card misses it.
    rkau_clock clock{};
    // The first game gets this seed, and each game after it the next number.
    std::uint64_t seed = 0;
    // The cards of the player at the start of each game, and their order in a fight.
    std::vector<rules::PackRow> pack{rules::start_pack.begin(), rules::start_pack.end()};
    rules::PackOrder pack_order = rules::PackOrder::mixed;
    // Nothing: a game is the way through all three fights. With an enemy, each game is
    // only one fight against it.
    std::optional<rules::Enemy> enemy;
    FirstScreen first_screen = FirstScreen::title;
    // The saved settings. Nothing: this is the first start, so the game begins
    // with the sound delay test when there is an audio device.
    std::optional<Settings> settings;
    // Saves the settings after each change. It can be empty.
    ChangeSettings save_settings;
    // The saved best score. 0: there is none.
    int best_score = 0;
    // Saves each new best score. It can be empty.
    std::function<void(int score)> save_best_score;
    // Gets each problem, for example a warning about an asset.
    std::function<void(std::string_view)> log;
};

// The game has the UI context and the audio context. The program gives it the
// input and the time, and shows and plays the result.
class Game {
  public:
    // Loads the texts and the sounds. The first update shows the first screen.
    // Gives null, after a call of `log`, when that fails.
    [[nodiscard]] static std::unique_ptr<Game> create(GameOptions options);

    ~Game() = default;
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    // Runs one frame for a screen of `width` x `height` pixels. Gives false,
    // after a call of `log`, when the UI or the audio fails.
    [[nodiscard]] bool update(float width, float height, float delta_time);

    // True after the player chose Quit.
    [[nodiscard]] bool wants_quit() const noexcept {
        return screen_ != nullptr && screen_->choice() == Choice::quit;
    }

    // The document of the screen that shows.
    [[nodiscard]] rkui_document screen() const noexcept {
        return screen_ == nullptr ? 0 : screen_->document();
    }

    // Takes the input and gives the draw list.
    [[nodiscard]] rkui_context* ui() const noexcept { return ui_.get(); }

    // Gives the sound to the audio device.
    [[nodiscard]] rkau_context* audio() const noexcept { return audio_->context(); }

    // The seconds from a call of the audio device to the ear of the player, as the
    // device tells them. The game adds the correction of the player. With no call
    // before the first update, there is no audio device.
    void set_device_delay(float seconds) const { audio_->set_device_delay(seconds); }

    // The seconds from update to the eye of the player.
    void set_picture_delay(float seconds) const noexcept { audio_->set_picture_delay(seconds); }

    // The time of the press that ui() gets next. The press that plays a card
    // must be on the beat at this time, and not at the time of the frame.
    void set_press_time(std::uint64_t time) const noexcept { audio_->set_press_time(time); }

  private:
    struct Destroy {
        void operator()(rkui_context* context) const noexcept { rkui_context_destroy(context); }
    };

    explicit Game(GameOptions options)
        : options_(std::move(options)), settings_(options_.settings.value_or(Settings{})) {}

    [[nodiscard]] bool create_audio();
    [[nodiscard]] bool load_texts(const rkui_file_interface& files);
    [[nodiscard]] bool create_ui();
    [[nodiscard]] bool open_first_screen();
    [[nodiscard]] bool open_title();
    [[nodiscard]] bool open_new_game();
    // Opens the place on the way where the player is. A new part of the game starts with
    // its story.
    [[nodiscard]] bool open_stop();
    [[nodiscard]] bool open_story();
    // The same place with no story.
    [[nodiscard]] bool open_stop_after_story();
    [[nodiscard]] bool open_fight(rules::Fight fight, rules::Way* way);
    // `focus` is the id of the button that gets the focus when the player comes back.
    [[nodiscard]] bool open_your_cards(YourCardsScreen::Use use, std::string_view focus);
    [[nodiscard]] bool open_settings();
    // `next` is the screen after the test.
    [[nodiscard]] bool open_delay_test(Choice next);
    // Opens the screen that the player chose.
    [[nodiscard]] bool change_screen();
    [[nodiscard]] ChangeSettings change_settings();
    // The player won the game.
    void keep_best_score();
    [[nodiscard]] bool fail(std::string_view problem) const;

    // The user data of each callback is the game.
    static void on_sound(void* user_data, const rkui_sound* sound);
    static rkui_result on_look_up_text(void* user_data, const char* key, std::size_t key_length,
                                       const char* language, std::size_t language_length,
                                       const char** out_text, std::size_t* out_text_length);
    static void on_text(void* user_data, const rkui_call* call);

    GameOptions options_;
    Settings settings_;
    std::unique_ptr<Audio> audio_;
    Texts texts_;
    // The UI reads the result of text() after the call.
    std::string text_result_;
    // The UI asks for a text again and again, but one report is enough.
    std::set<std::string> missing_texts_;
    std::unique_ptr<rkui_context, Destroy> ui_;
    // Nothing before the first game, and when each game is only one fight. The screen
    // uses it, so the screen goes first.
    std::unique_ptr<rules::Way> way_;
    // The last won game made the best score.
    bool new_best_score_ = false;
    // The id of the element that gets the focus on the next screen of the way. Empty: the
    // screen decides.
    std::string focus_on_way_;
    std::unique_ptr<Screen> screen_;
};

} // namespace insert_beat::game
