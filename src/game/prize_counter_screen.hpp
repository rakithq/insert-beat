// The prize counter, where the player pays with the tokens of the won fights.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/way.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace insert_beat::game {

class PrizeCounterScreen final : public Screen {
  public:
    // `way` must be at the prize counter, and it must exist as long as the screen. The
    // element with the id `focus` gets the focus first. When it is empty, or when the
    // player cannot buy that prize any more, the first prize that the player can buy
    // gets it. Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui, Audio& audio,
                                                        const std::string& assets_folder,
                                                        rules::Way& way, std::string_view focus);

  private:
    PrizeCounterScreen(rkui_context* ui, Audio& audio, rules::Way& way, std::string_view focus);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override { return first_focus_; }

    // The functions that the HTML calls. The first press on a card or on the health
    // chooses it, and the second one buys it. A press on a dark prize does nothing.
    void press_card(std::size_t place);
    void press_health();
    // Opens the cards of the player. The player pays there.
    void press_take_out();
    void go_on();

    // The first press chooses `prize`. Gives true at the second one.
    [[nodiscard]] bool is_second_press(rules::Prize prize, std::size_t place);
    void show_bought_prize();
    [[nodiscard]] bool can_buy(rules::Prize prize) const noexcept {
        return way_->obstacle_to(prize) == rules::Obstacle::none;
    }
    // The id of the first prize that the player can buy, or the one of the button that
    // goes on.
    [[nodiscard]] std::string first_open_prize() const;
    // Why the prize is dark: the end of a name in the language file. Empty: it is not.
    [[nodiscard]] const char* reason_against(rules::Prize prize) const noexcept;

    void bind_cards();
    void bind_services();
    void add_functions();

    // The two prizes that are no cards.
    struct Service {
        rules::Prize prize;
        const char* id;
        // The name in the language file and in the style sheet.
        const char* name;
    };
    static constexpr std::array<Service, 2> services{
        {
            {.prize = rules::Prize::health, .id = "health", .name = "health"},
            {.prize = rules::Prize::take_out, .id = "take-out", .name = "take_out"},
        },
    };

    Audio* audio_;
    rules::Way* way_;
    std::string first_focus_;

    struct Chosen {
        rules::Prize prize = rules::Prize::card;
        std::size_t place = 0;
        bool operator==(const Chosen&) const = default;
    };
    std::optional<Chosen> chosen_;
    bool has_chosen_ = false;
    float health_percent_ = 0.0F;
};

} // namespace insert_beat::game
