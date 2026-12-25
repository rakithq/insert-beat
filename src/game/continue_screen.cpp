#include "game/continue_screen.hpp"

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> ContinueScreen::create(rkui_context* ui, const Audio& audio,
                                               const std::string& assets_folder, rules::Way& way) {
    std::unique_ptr<ContinueScreen> screen(new ContinueScreen(ui, audio, way));
    return screen->load(assets_folder + "ui/continue.html") ? std::move(screen) : nullptr;
}

ContinueScreen::ContinueScreen(rkui_context* ui, const Audio& audio, rules::Way& way)
    : Screen(ui, "continue"), audio_(&audio), way_(&way),
      enemy_health_(rules::enemy_health_after(rules::enemies::all.at(way.state().fight).health,
                                              way.state().continues + 1)),
      full_enemy_health_(rules::enemies::all.at(way.state().fight).health) {
    bind("number", &number_);
    bind("waits", &waits_);
    bind("size", &size_);
    bind("glow", &glow_);
    bind("enemy_health", &enemy_health_);
    bind("full_enemy_health", &full_enemy_health_);
    bind("cost", &cost_);
    add_function(
        "try_again",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<ContinueScreen*>(screen)->try_again();
        },
        this);
    add_function(
        "to_title",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<ContinueScreen*>(screen)->choose(Choice::title);
        },
        this);
}

float ContinueScreen::count_beats(float delta_time) {
    const std::optional<Audio::Beat> beat = audio_->beat();
    if (!beat) {
        // The tempo of the music in events.toml.
        constexpr float whole_beat = 0.5F;
        seconds_ += delta_time;
        while (seconds_ >= whole_beat) {
            seconds_ -= whole_beat;
            ++beats_;
        }
        return seconds_ / whole_beat;
    }
    if (!place_) {
        place_ = beat->place;
        // The first number shows for about one beat, so it also gets the next beat when
        // this one is almost over.
        constexpr float most_over = 0.5F;
        beats_ -= beat->fraction > most_over ? 1 : 0;
    }
    constexpr std::size_t places = rules::beats_in_a_bar;
    const std::size_t passed = (beat->place + places - *place_) % places;
    // One place back is no new beat: the player hears the music later, because the audio
    // device changed.
    if (passed < places - 1) {
        beats_ += static_cast<int>(passed);
        place_ = beat->place;
    }
    return beat->fraction;
}

void ContinueScreen::advance(float delta_time) {
    const float to_next = 1.0F - count_beats(delta_time);
    number_ = std::clamp(first_number - beats_, 0, first_number);
    waits_ = number_ == 0;
    // Bright on the beat and then dark, as the ring of a fight: 2 times in a second. More
    // could hurt people with photosensitive epilepsy.
    glow_ = waits_ ? 0.0F : to_next * to_next;
    constexpr float growth = 0.12F;
    size_ = 1.0F + (growth * glow_);
}

void ContinueScreen::try_again() {
    // A second press does nothing: the way is at the fight then.
    if (way_->try_again()) {
        choose(Choice::go_on);
    }
}

} // namespace insert_beat::game
