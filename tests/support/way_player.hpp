// Plays a whole game on the real screens. It also plays the rules with the same seed and
// the same choices, so it knows what each screen must show.
#pragma once

#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"
#include "simulated_players.hpp"
#include "test_game.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::test {

// The settings of the game must have the beat level "always": then each card is on the
// beat, and the player wins each fight.
class WayPlayer {
  public:
    // The devices of the test.
    struct Hands {
        // One press on the element with this id.
        std::function<void(std::string_view id)> press;
        // Runs one frame.
        std::function<void()> wait;
    };

    // The game shows the first fight.
    WayPlayer(const TestGame& game, std::uint64_t seed, Hands hands)
        : game_(&game), hands_(std::move(hands)), way_(seed) {}

    [[nodiscard]] const rules::WayState& state() const noexcept { return way_.state(); }

    void press(std::string_view id) {
        CHECK(game_->shows(id));
        hands_.press(id);
        hands_.wait();
    }

    // Reads the story, and starts the part that comes after it.
    void read_story(std::string_view first_line) {
        CHECK(game_->text_of("line-1") == first_line);
        CHECK(game_->focus() == "go-on");
        check_column(*game_, {"line-1", "line-2", "line-3", "go-on"});
        // Each line has only one row.
        CHECK(game_->box_of("line-1").height < 60.0F);
        CHECK(game_->box_of("line-2").height < 60.0F);
        CHECK(game_->box_of("line-3").height < 60.0F);
        press("go-on");
    }

    // Plays the fight until the choices at its end show.
    void play_fight() {
        const CarefulPlayer player(1.0);
        play_fight_with([&](const rules::FightState& fight) { return player.choose(fight); });
        CHECK(game_->text_of("won") == "You win");
    }

    // Plays no card, so the player loses.
    void lose_fight() {
        play_fight_with([](const rules::FightState&) { return std::nullopt; });
        CHECK(game_->text_of("lost") == "You lose");
    }

    void try_again() {
        CHECK(game_->focus() == "continue");
        press("continue");
        CHECK(way_.try_again());
    }

    [[nodiscard]] const rules::Reward& reward() const noexcept { return reward_; }

    void take_new_card(std::size_t place) {
        check_player("health");
        press_twice(std::format("card-{}", place));
        CHECK(way_.take_new_card(place));
    }

    void buy_card(std::size_t place) {
        press_twice(std::format("card-{}", place));
        CHECK(way_.buy_card(place));
        check_counter();
    }

    void buy_health() {
        press_twice("health");
        CHECK(way_.buy_health());
        check_counter();
    }

    // Takes the first Quick jab out. It is the first card on the screen too.
    void take_out_quick_jab() {
        press("take-out");
        CHECK(game_->shows("take"));
        CHECK(game_->count(".card") == static_cast<int>(state().pack.size()));
        press_twice("card-0");
        const auto card =
            std::ranges::find(state().pack, std::string_view("quick_jab"), &rules::Card::id);
        CHECK(way_.take_out_card(static_cast<std::size_t>(card - state().pack.begin())));
        check_counter();
    }

    void leave_counter() {
        press("go-on");
        CHECK(way_.leave_prize_counter());
    }

    void check_counter() const { check_player("health-now"); }

  private:
    template <class Choose> void play_fight_with(const Choose& choose) {
        rules::Fight fight = way_.make_fight();
        CHECK(game_->text_of("enemy-health") ==
              std::format("{0} / {0}", fight.state().enemy_health));
        check_fight(fight.state());
        while (fight.state().outcome == rules::Outcome::open) {
            const std::optional<std::size_t> place = choose(fight.state());
            if (place) {
                press_twice(std::format("card-{}", *place));
                fight.play(*place, true);
            } else {
                press("end-turn");
                fight.end_turn();
                wait_until([&] {
                    return game_->shows("result") || (game_->count(".card") > 0 && can_play());
                });
            }
            if (fight.state().outcome == rules::Outcome::open) {
                check_fight(fight.state());
            }
        }
        wait_until([&] { return game_->shows("result"); });
        reward_ = way_.end_fight(fight.state()).value_or(rules::Reward{});
        // The health has the reward already, and nothing tells the next action of the enemy.
        CHECK(game_->text_of("player-health") ==
              std::format("{} / {}",
                          fight.state().outcome == rules::Outcome::won ? state().health : 0,
                          rules::most_health));
        CHECK(game_->count(".next") == 0);
        CHECK(!game_->shows("arrows-help"));
        // All fights of a way go on.
        CHECK(game_->focus() == "go-on");
        CHECK(!game_->shows("play-again"));
        CHECK(!game_->shows("to-title"));
    }

    void press_twice(std::string_view id) {
        press(id);
        press(id);
    }

    [[nodiscard]] bool can_play() const {
        return game_->shows("end-turn") && !game_->focus().empty();
    }

    void wait_until(const std::function<bool()>& done) const {
        constexpr int most_frames = 600;
        for (int frame = 0; frame < most_frames && !done(); ++frame) {
            hands_.wait();
        }
        CHECK(done());
    }

    void check_player(std::string_view health) const {
        CHECK(game_->text_of(health) == std::format("{} / 50", state().health));
        CHECK(game_->text_of("tokens") == std::to_string(state().tokens));
    }

    void check_fight(const rules::FightState& fight) const {
        CHECK(game_->text_of("player-health") == std::format("{} / 50", fight.player_health));
        REQUIRE(game_->count(".card") == static_cast<int>(fight.hand.size()));
        for (std::size_t place = 0; place < fight.hand.size(); ++place) {
            CHECK(game_->count(std::format("#card-{}.{}", place, fight.hand[place].id)) == 1);
        }
    }

    const TestGame* game_;
    Hands hands_;
    rules::Way way_;
    rules::Reward reward_;
};

// A new game from its first story to the end screen. The player loses the second fight
// once, and buys each prize that the tokens are enough for.
inline void play_whole_game(const TestGame& game, WayPlayer& player) {
    player.read_story("Two in the morning. You clean the arcade, as always.");
    for (int fight = 1; fight <= 2; ++fight) {
        if (fight == 2) {
            player.lose_fight();
            player.press("go-on");
            player.try_again();
        }
        player.play_fight();
        player.press("go-on");
        player.take_new_card(1);
        player.check_counter();
        // The first press on another prize puts this one down.
        player.press("card-0");
        player.buy_card(2);
        player.take_out_quick_jab();
        if (player.state().health < rules::most_health && player.state().tokens >= 6) {
            player.buy_health();
        }
        const std::size_t cards = player.state().pack.size();
        CHECK(std::cmp_equal(cards, 10 + fight));
        player.leave_counter();
        player.read_story(fight == 1 ? "The claw machine gives you a toy and is quiet again."
                                     : "The dance machine takes a bow and turns its lights off.");
    }
    player.play_fight();
    CHECK(player.state().stop == rules::Stop::won);
    CHECK(!game.shows("got-tokens"));
    player.press("go-on");
    player.read_story("The hall is quiet, and the floor is almost clean.");
    CHECK(game.text_of("total") == std::to_string(player.state().score.total()));
    CHECK(game.text_of("points-continues") == "-500");
    CHECK(game.focus() == "play-again");
    CHECK(game.problems.empty());
}

} // namespace insert_beat::test
