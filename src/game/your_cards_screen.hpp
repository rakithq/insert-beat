// All cards of the player in a grid. At the prize counter, the player can also take one
// of them out of the pack here.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/way.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace insert_beat::game {

class YourCardsScreen final : public Screen {
  public:
    enum class Use : std::uint8_t { look, take_out };

    // `way` must exist as long as the screen. Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui, Audio& audio,
                                                        const std::string& assets_folder,
                                                        rules::Way& way, Use use);

  private:
    YourCardsScreen(rkui_context* ui, Audio& audio, rules::Way& way, Use use);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override { return "card-0"; }

    // The functions that the HTML calls. When the player takes a card out, the first
    // press chooses it, and the second one takes it out. To go back pays nothing.
    void press_card(std::size_t place);
    void go_back();
    // Puts the chosen card down. With no chosen card, it goes back.
    void put_down();

    void bind_cards();

    Audio* audio_;
    rules::Way* way_;
    struct PackCard {
        rules::Card card;
        std::size_t place_in_pack = 0;
    };
    // In the order in which the screen shows them: equal cards are together.
    std::vector<PackCard> cards_;
    std::optional<std::size_t> chosen_;
    std::int32_t count_;
    std::int32_t price_;
    bool takes_out_;
    bool has_chosen_ = false;
};

} // namespace insert_beat::game
