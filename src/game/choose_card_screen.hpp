// The screen after a won fight: the player takes one of three new cards or none.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/way.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace insert_beat::game {

class ChooseCardScreen final : public Screen {
  public:
    // `way` must be at the new card, and it must exist as long as the screen. The
    // element with the id `focus` gets the focus first. Gives null when the screen does
    // not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui, Audio& audio,
                                                        const std::string& assets_folder,
                                                        rules::Way& way, std::string_view focus);

  private:
    ChooseCardScreen(rkui_context* ui, Audio& audio, rules::Way& way, std::string_view focus);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override { return first_focus_; }

    // The functions that the HTML calls. The first press on a card chooses it, and the
    // second one takes it.
    void press_card(std::size_t place);
    void skip();

    Audio* audio_;
    rules::Way* way_;
    std::string first_focus_;
    std::optional<std::size_t> chosen_;
    bool has_chosen_ = false;
};

} // namespace insert_beat::game
