#include "game/delay_test_screen.hpp"

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "game/sound_delay.hpp"
#include "rakit_ui.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> DelayTestScreen::create(rkui_context* ui, Audio& audio,
                                                const std::string& assets_folder, Saved saved,
                                                Choice next) {
    std::unique_ptr<DelayTestScreen> screen(new DelayTestScreen(ui, audio, std::move(saved), next));
    if (!screen->load(assets_folder + "ui/delay_test.html")) {
        return nullptr;
    }
    screen->start();
    return screen;
}

DelayTestScreen::DelayTestScreen(rkui_context* ui, Audio& audio, Saved saved, Choice next)
    : Screen(ui, "test"), audio_(&audio), saved_(std::move(saved)), next_(next),
      leave_text_(next == Choice::settings ? "back" : "skip") {
    bind("presses", &presses_);
    bind("correction", &correction_);
    bind("leave_text", leave_text_);
    bind("listens", &listens_);
    bind("found", &found_);
    bind("too_different", &too_different_);
    bind("silent", &silent_);
    bind("locked", &locked_);
    add_function(
        "press",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<DelayTestScreen*>(screen)->press();
        },
        this);
    add_function(
        "start",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<DelayTestScreen*>(screen)->start();
        },
        this);
    add_function(
        "leave",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<DelayTestScreen*>(screen)->leave();
        },
        this);
}

void DelayTestScreen::advance(float delta_time) {
    // A long delay also makes a short silence at the start of the test.
    constexpr float short_silence = 2.0F;
    silent_time_ = audio_->beat_fraction() ? 0.0F : silent_time_ + delta_time;
    silent_ = silent_time_ > short_silence;
    locked_time_left_ = std::max(locked_time_left_ - delta_time, 0.0F);
    locked_ = locked_time_left_ > 0.0F;
    listens_ = step_ == Step::listens;
    found_ = step_ == Step::found;
    too_different_ = step_ == Step::too_different;
}

std::string DelayTestScreen::focus_target() const {
    if (step_ == Step::listens) {
        return "press";
    }
    if (locked_) {
        return {};
    }
    return step_ == Step::found ? "done" : "again";
}

void DelayTestScreen::start() {
    step_ = Step::listens;
    presses_ = 0;
    silent_time_ = 0.0F;
    audio_->start_delay_test_music();
}

void DelayTestScreen::press() {
    const std::optional<double> seconds = audio_->press_from_beat();
    if (step_ != Step::listens || !seconds) {
        return;
    }
    // Presses on another device say nothing about this one.
    if (device_delay_ != audio_->device_delay()) {
        device_delay_ = audio_->device_delay();
        presses_ = 0;
    }
    std::span(test_.presses)[static_cast<std::size_t>(presses_)] = *seconds;
    ++presses_;
    if (std::cmp_equal(presses_, presses_in_delay_test)) {
        finish();
    }
}

void DelayTestScreen::finish() {
    audio_->stop_music();
    // A player who still presses with the click must not choose a button by
    // accident.
    constexpr float locked_time = 1.5F;
    locked_time_left_ = locked_time;
    test_.device_delay = static_cast<double>(device_delay_.value_or(0.0F));
    test_.output_delay = static_cast<double>(audio_->output_delay());
    const std::optional<int> correction = find_delay_correction(test_);
    if (!correction) {
        step_ = Step::too_different;
        return;
    }
    step_ = Step::found;
    correction_ = *correction;
    saved_.settings.delay_correction = *correction;
    saved_.change(saved_.settings);
}

void DelayTestScreen::leave() {
    audio_->stop_music();
    // At the first start, this saves that the player saw the test. A result is
    // in the file already.
    if (next_ == Choice::title && step_ != Step::found) {
        saved_.change(saved_.settings);
    }
    choose(next_);
}

} // namespace insert_beat::game
