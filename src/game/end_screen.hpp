// The end of a won game: the score, the best score and the credits.
#pragma once

#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/score.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace insert_beat::game {

class EndScreen final : public Screen {
  public:
    // The best score of all games, also of this one.
    struct Best {
        // 0: there is none.
        int score = 0;
        // This game made it.
        bool is_new = false;
    };

    // Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui,
                                                        const std::string& assets_folder,
                                                        const rules::Score& score, Best best);

  private:
    EndScreen(rkui_context* ui, const rules::Score& score, Best best);

    [[nodiscard]] std::string focus_target() const override { return "play-again"; }

    rules::Score score_;
    std::int32_t total_;
    std::int32_t best_score_;
    bool new_best_;
};

} // namespace insert_beat::game
