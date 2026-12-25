// Whole games with one device, and the wheel of the mouse.
#include "app/input.hpp"
#include "game/game.hpp"
#include "game/settings.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "test_game.hpp"
#include "way_player.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_stdinc.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::app::send_event;
using insert_beat::game::BeatLevel;
using insert_beat::game::FirstScreen;
using insert_beat::game::Settings;
using insert_beat::test::play_whole_game;
using insert_beat::test::TestGame;
using insert_beat::test::WayPlayer;

namespace {

enum class Button : std::uint8_t { up, down, left, right, accept };

void press_on_keyboard(const TestGame& game, Button button) {
    SDL_Event event{};
    switch (button) {
    case Button::up:
        event.key.key = SDLK_UP;
        break;
    case Button::down:
        event.key.key = SDLK_DOWN;
        break;
    case Button::left:
        event.key.key = SDLK_LEFT;
        break;
    case Button::right:
        event.key.key = SDLK_RIGHT;
        break;
    case Button::accept:
        event.key.key = SDLK_RETURN;
        break;
    }
    for (const bool down : {true, false}) {
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.down = down;
        send_event(*game.game, event, 1.0F);
    }
}

void press_on_gamepad(const TestGame& game, Button button) {
    SDL_GamepadButton pressed = SDL_GAMEPAD_BUTTON_SOUTH;
    switch (button) {
    case Button::up:
        pressed = SDL_GAMEPAD_BUTTON_DPAD_UP;
        break;
    case Button::down:
        pressed = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
        break;
    case Button::left:
        pressed = SDL_GAMEPAD_BUTTON_DPAD_LEFT;
        break;
    case Button::right:
        pressed = SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
        break;
    case Button::accept:
        break;
    }
    SDL_Event event{};
    event.gbutton.button = static_cast<Uint8>(pressed);
    for (const bool down : {true, false}) {
        event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        event.gbutton.down = down;
        send_event(*game.game, event, 1.0F);
    }
}

using Press = void (*)(const TestGame& game, Button button);

void press_and_update(const TestGame& game, Press press, Button button) {
    press(game, button);
    REQUIRE(game.update());
}

// Goes to the element as a player does it: always in the direction where it is.
void go_to(const TestGame& game, Press press, std::string_view id) {
    constexpr int most_steps = 30;
    for (int step = 0; step < most_steps && game.focus() != id; ++step) {
        const std::string before = game.focus();
        REQUIRE(!before.empty());
        const auto from = game.middle_of(before);
        const auto to = game.middle_of(id);
        const Button across = to.x < from.x ? Button::left : Button::right;
        const Button along = to.y < from.y ? Button::up : Button::down;
        const bool wide = std::abs(to.x - from.x) > std::abs(to.y - from.y);
        press_and_update(game, press, wide ? across : along);
        if (game.focus() == before) {
            press_and_update(game, press, wide ? along : across);
        }
    }
    CHECK(game.focus() == id);
}

void play_whole_game_with(Press press) {
    constexpr std::uint64_t seed = 7;
    const TestGame game({.seed = seed, .settings = Settings{.beat_level = BeatLevel::always}});
    REQUIRE(game.update());
    CHECK(game.focus() == "play");
    press_and_update(game, press, Button::accept);
    WayPlayer player(game, seed,
                     {
                         .press =
                             [&](std::string_view id) {
                                 go_to(game, press, id);
                                 press(game, Button::accept);
                             },
                         .wait = [&] { REQUIRE(game.update()); },
                     });
    play_whole_game(game, player);
}

} // namespace

TEST_CASE("a player with only a keyboard plays a whole game") {
    play_whole_game_with(press_on_keyboard);
}

TEST_CASE("a player with only a gamepad plays a whole game") {
    play_whole_game_with(press_on_gamepad);
}

TEST_CASE("the wheel of the mouse scrolls the cards of the player") {
    const TestGame game({
        .first_screen = FirstScreen::your_cards,
        .cards = std::vector<std::string_view>(20, "laser"),
    });
    REQUIRE(game.update());
    game.point_at("pack");
    REQUIRE(game.update());
    const float top = game.box_of("card-0").y;
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    // One step toward the player, on a screen with 2 pixels in a point.
    wheel.wheel.y = -1.0F;
    send_event(*game.game, wheel, 2.0F);
    REQUIRE(game.update());
    CHECK(std::abs(top - 200.0F - game.box_of("card-0").y) < 1.0F);
    wheel.wheel.y = 5.0F;
    send_event(*game.game, wheel, 1.0F);
    REQUIRE(game.update());
    CHECK(std::abs(top - game.box_of("card-0").y) < 1.0F);
    // The focus moves with no change of the place, and then the panel follows it.
    CHECK(game.focus() == "card-0");
    for (int step = 0; step < 3; ++step) {
        press_and_update(game, press_on_keyboard, Button::down);
    }
    CHECK(game.focus() == "card-18");
    CHECK(game.problems.empty());
}
