// The screen after a lost fight: a countdown on the beat, and the choice to try the same
// fight again.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/score.hpp"
#include "rules/way.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace insert_beat::game {

class ContinueScreen final : public Screen {
  public:
    // `way` must be at a lost fight, and it must exist as long as the screen. Gives null
    // when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen>
    create(rkui_context* ui, const Audio& audio, const std::string& assets_folder, rules::Way& way);

  private:
    ContinueScreen(rkui_context* ui, const Audio& audio, rules::Way& way);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override { return "continue"; }

    // The function that the HTML calls.
    void try_again();

    // Counts the beats that the player hears. Gives the part of the beat that is over.
    // With no music, the beats come from the time of the frames.
    float count_beats(float delta_time);

    const Audio* audio_;
    rules::Way* way_;
    // The beats since the first number came. Less than 0: the next beat does not count.
    int beats_ = 0;
    // The last place in the bar. Nothing until the player hears music.
    std::optional<std::size_t> place_;
    // The age of the beat with no music.
    float seconds_ = 0.0F;

    // Values for the HTML.
    static constexpr std::int32_t first_number = 9;
    std::int32_t number_ = first_number;
    bool waits_ = false;
    float size_ = 1.0F;
    float glow_ = 0.0F;
    std::int32_t enemy_health_;
    std::int32_t full_enemy_health_;
    std::int32_t cost_ = -rules::points_for_one(rules::ScorePart::continues);
};

} // namespace insert_beat::game
