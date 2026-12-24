// The sound delay test: the player presses a button on 16 clicks.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "game/settings.hpp"
#include "game/sound_delay.hpp"
#include "rakit_ui.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace insert_beat::game {

class DelayTestScreen final : public Screen {
  public:
    struct Saved {
        Settings settings;
        ChangeSettings change;
    };

    // Starts the test. Gives null when the screen does not load. `next` is the
    // screen after the test.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui, Audio& audio,
                                                        const std::string& assets_folder,
                                                        Saved saved, Choice next);

  private:
    DelayTestScreen(rkui_context* ui, Audio& audio, Saved saved, Choice next);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override;

    // The functions that the HTML calls.
    void start();
    void press();
    void leave();

    void finish();

    enum class Step : std::uint8_t { listens, found, too_different };

    Audio* audio_;
    Saved saved_;
    Choice next_;
    // The end of the name of the text on the button that leaves the test.
    const char* leave_text_;
    Step step_ = Step::listens;
    DelayTest test_;
    std::int32_t presses_ = 0;
    // The delay of the audio device in these presses.
    std::optional<float> device_delay_;
    // The seconds for which the player hears no click.
    float silent_time_ = 0.0F;
    float locked_time_left_ = 0.0F;

    // Values for the HTML that come from the others.
    std::int32_t correction_ = 0;
    bool listens_ = true;
    bool found_ = false;
    bool too_different_ = false;
    bool silent_ = false;
    bool locked_ = false;
};

} // namespace insert_beat::game
