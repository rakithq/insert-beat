#include "app/input.hpp"
#include "played_game.hpp"
#include "rakit_test.hpp"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_stdinc.h>

#include <string>
#include <string_view>

using insert_beat::app::cancel_press;
using insert_beat::app::send_event;
using insert_beat::test::PlayedGame;
using insert_beat::test::TestGame;

namespace {

SDL_Event key(SDL_Keycode code, bool down, SDL_Keymod modifiers = SDL_KMOD_NONE) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.key = code;
    event.key.mod = modifiers;
    event.key.down = down;
    return event;
}

SDL_Event gamepad_button(SDL_GamepadButton button, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.button = static_cast<Uint8>(button);
    event.gbutton.down = down;
    return event;
}

SDL_Event mouse_button(Uint8 button, bool down, float x, float y) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = button;
    event.button.down = down;
    event.button.x = x;
    event.button.y = y;
    return event;
}

} // namespace

TEST_CASE("the arrow keys and Tab move the focus") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    send_event(*title.game, key(SDLK_DOWN, true), 1.0F);
    send_event(*title.game, key(SDLK_DOWN, false), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(*title.game, key(SDLK_UP, true), 1.0F);
    CHECK(title.focus() == "play");
    send_event(*title.game, key(SDLK_TAB, true), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(*title.game, key(SDLK_TAB, true, SDL_KMOD_LSHIFT), 1.0F);
    CHECK(title.focus() == "play");
}

TEST_CASE("Enter and Space press the button with the focus") {
    for (const SDL_Keycode accept : {SDLK_RETURN, SDLK_KP_ENTER, SDLK_SPACE}) {
        TestGame title;
        REQUIRE(title.game != nullptr);
        REQUIRE(title.update());
        send_event(*title.game, key(SDLK_DOWN, true), 1.0F);
        send_event(*title.game, key(SDLK_DOWN, true), 1.0F);
        send_event(*title.game, key(accept, true), 1.0F);
        // The keyboard repeats a key that is held.
        send_event(*title.game, key(accept, true), 1.0F);
        CHECK(title.playing("ui_press") == 1);
        CHECK(!title.game->wants_quit());
        send_event(*title.game, key(accept, false), 1.0F);
        CHECK(title.game->wants_quit());
    }
}

TEST_CASE("a canceled press does not click, and the next press does") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    send_event(*title.game, key(SDLK_DOWN, true), 1.0F);
    send_event(*title.game, key(SDLK_DOWN, true), 1.0F);
    send_event(*title.game, key(SDLK_RETURN, true), 1.0F);
    cancel_press(title.game->ui());
    send_event(*title.game, key(SDLK_RETURN, false), 1.0F);
    CHECK(!title.game->wants_quit());
    CHECK(title.focus() == "quit");
    send_event(*title.game, key(SDLK_RETURN, true), 1.0F);
    send_event(*title.game, key(SDLK_RETURN, false), 1.0F);
    CHECK(title.game->wants_quit());
}

TEST_CASE("the d-pad moves the focus and A presses the button") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    for (int presses = 0; presses < 2; ++presses) {
        send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true), 1.0F);
        send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, false), 1.0F);
    }
    CHECK(title.focus() == "quit");
    send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_UP, true), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true), 1.0F);
    send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, true), 1.0F);
    CHECK(!title.game->wants_quit());
    send_event(*title.game, gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, false), 1.0F);
    CHECK(title.game->wants_quit());
}

namespace {

void press(const TestGame& game, SDL_Event down, SDL_Event up) {
    send_event(*game.game, down, 1.0F);
    REQUIRE(game.update());
    send_event(*game.game, up, 1.0F);
    REQUIRE(game.update());
}

void press_key(const TestGame& game, SDL_Keycode code) {
    press(game, key(code, true), key(code, false));
}

void press_button(const TestGame& game, SDL_GamepadButton button) {
    press(game, gamepad_button(button, true), gamepad_button(button, false));
}

} // namespace

TEST_CASE("the keyboard chooses, puts down and plays a card") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_key(game, SDLK_RIGHT);
    press_key(game, SDLK_RIGHT);
    CHECK(game.focus() == "card-2");
    press_key(game, SDLK_LEFT);
    CHECK(game.focus() == "card-1");
    press_key(game, SDLK_RETURN);
    CHECK(game.count(".chosen #card-1") == 1);
    press_key(game, SDLK_ESCAPE);
    CHECK(game.count(".chosen") == 0);
    press_key(game, SDLK_SPACE);
    CHECK(game.count(".card") == 5);
    press_key(game, SDLK_SPACE);
    CHECK(game.count(".card") == 4);
    CHECK(game.text_of("enemy-health") == "44 / 50");
}

TEST_CASE("the gamepad chooses, puts down and plays a card") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_button(game, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    press_button(game, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    CHECK(game.focus() == "card-2");
    press_button(game, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    CHECK(game.focus() == "card-1");
    press_button(game, SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(game.count(".chosen #card-1") == 1);
    press_button(game, SDL_GAMEPAD_BUTTON_EAST);
    CHECK(game.count(".chosen") == 0);
    press_button(game, SDL_GAMEPAD_BUTTON_SOUTH);
    press_button(game, SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(game.count(".card") == 4);
    CHECK(game.text_of("enemy-health") == "44 / 50");
}

namespace {

// In the text of a fight, < and > move to another card, and * chooses, plays or
// ends the turn.
void press_on_keyboard(const TestGame& game, char step) {
    if (step == '*') {
        press_key(game, SDLK_RETURN);
    } else {
        press_key(game, step == '<' ? SDLK_LEFT : SDLK_RIGHT);
    }
}

void press_on_gamepad(const TestGame& game, char step) {
    if (step == '*') {
        press_button(game, SDL_GAMEPAD_BUTTON_SOUTH);
    } else {
        press_button(game,
                     step == '<' ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    }
}

// Starts at Play, wins the fight of seed 7, and starts a new fight at Play again.
void win_a_fight(void (*press_step)(const TestGame& game, char step)) {
    const TestGame game({.seed = 7, .enemy = &insert_beat::rules::enemies::claw_machine});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_step(game, '*');
    for (const std::string_view turn :
         {">>*******", ">**<**>*****", "*********", "*******", "**>>*****", ">>>****"}) {
        CHECK(game.count(".light.on") == 3);
        for (const char step : turn) {
            press_step(game, step);
        }
        // More than all steps of the enemy.
        for (int frame = 0; frame < 150; ++frame) {
            REQUIRE(game.update());
        }
    }
    CHECK(game.text_of("won") == "You win");
    CHECK(game.text_of("player-health") == "49 / 50");
    press_step(game, '*');
    CHECK(game.text_of("enemy-health") == "50 / 50");
    CHECK(game.problems.empty());
}

} // namespace

TEST_CASE("a player with only a keyboard wins a whole fight and plays again") {
    win_a_fight(press_on_keyboard);
}

TEST_CASE("a player with only a gamepad wins a whole fight and plays again") {
    win_a_fight(press_on_gamepad);
}

TEST_CASE("the d-pad goes down to End turn and up to a card") {
    const TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    press_button(game, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    CHECK(game.focus() == "end-turn");
    press_button(game, SDL_GAMEPAD_BUTTON_DPAD_UP);
    CHECK(game.focus() == "card-0");
}

// The keyboard repeats a key that is held. Choose and play need two presses.
TEST_CASE("a held key counts as one press") {
    TestGame game({.seed = 7, .start_with_fight = true});
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    for (int repeats = 0; repeats < 5; ++repeats) {
        send_event(*game.game, key(SDLK_RETURN, true), 1.0F);
        REQUIRE(game.update());
    }
    CHECK(game.count(".chosen") == 1);
    CHECK(game.count(".card") == 5);
}

// A screen with 2 pixels in a point: the button is at half its pixels.
TEST_CASE("the left mouse button clicks at its place in pixels") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    const auto [x, y] = title.middle_of("quit");
    send_event(*title.game, mouse_button(SDL_BUTTON_RIGHT, true, x / 2.0F, y / 2.0F), 2.0F);
    send_event(*title.game, mouse_button(SDL_BUTTON_RIGHT, false, x / 2.0F, y / 2.0F), 2.0F);
    CHECK(!title.game->wants_quit());
    send_event(*title.game, mouse_button(SDL_BUTTON_LEFT, true, x / 2.0F, y / 2.0F), 2.0F);
    send_event(*title.game, mouse_button(SDL_BUTTON_LEFT, false, x / 2.0F, y / 2.0F), 2.0F);
    CHECK(title.game->wants_quit());
}

TEST_CASE("the button under the mouse shows it, until the mouse leaves the window") {
    TestGame title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    const auto [x, y] = title.middle_of("settings");
    const std::string normal = title.style_of("settings", "background-color");
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x / 2.0F;
    event.motion.y = y / 2.0F;
    send_event(*title.game, event, 2.0F);
    REQUIRE(title.update());
    CHECK(title.style_of("settings", "background-color") != normal);
    event = SDL_Event{};
    event.type = SDL_EVENT_WINDOW_MOUSE_LEAVE;
    send_event(*title.game, event, 2.0F);
    REQUIRE(title.update());
    CHECK(title.style_of("settings", "background-color") == normal);
}

// SDL tells when the player pressed, and the game reads the event later.
TEST_CASE("a card counts with the time of the press, on each device") {
    for (const bool plays_on_beat : {true, false}) {
        for (const std::string_view device : {"keyboard", "gamepad", "mouse"}) {
            PlayedGame play;
            play.run(1.0);
            const auto [x, y] = play.game.middle_of("card-0");
            const auto press = [&](double time) {
                for (const bool down : {true, false}) {
                    SDL_Event event = key(SDLK_RETURN, down);
                    if (device == "gamepad") {
                        event = gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, down);
                    } else if (device == "mouse") {
                        event = mouse_button(SDL_BUTTON_LEFT, down, x, y);
                    }
                    event.common.timestamp = PlayedGame::clock_time(time);
                    send_event(*play.game.game, event, 1.0F);
                }
            };
            const double beat = play.beat(4.0);
            press(play.now());
            // The game stood still for 0.2 seconds after the press.
            play.run_to(beat + (plays_on_beat ? 0.2 : 0.3));
            press(play.now() - 0.2);
            play.run(0.5);
            CHECK(play.game.text_of("enemy-health") == (plays_on_beat ? "41 / 50" : "44 / 50"));
        }
    }
}

namespace {

// Goes to the sound delay test and waits until the player hears the clicks.
void open_delay_test(PlayedGame& play) {
    play.press_at(play.now(), "settings");
    play.press_at(play.now(), "start-test");
    REQUIRE(play.game.shows("press"));
    play.skip(1.0);
}

} // namespace

TEST_CASE("a held key or button is one press in the sound delay test") {
    PlayedGame play({.start_with_fight = false});
    open_delay_test(play);
    SDL_Event repeat = key(SDLK_SPACE, true);
    repeat.key.repeat = true;
    for (const SDL_Event& event : {
             key(SDLK_SPACE, true),
             repeat,
             repeat,
             repeat,
             key(SDLK_SPACE, false),
             gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, true),
             gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, false),
         }) {
        SDL_Event timed = event;
        timed.common.timestamp = PlayedGame::clock_time(play.now());
        send_event(*play.game.game, timed, 1.0F);
        play.run_frame();
    }
    CHECK(play.game.text_of("count") == "2 of 16");
}

TEST_CASE("a held Escape goes back one screen, and the right gamepad button too") {
    PlayedGame play({.start_with_fight = false});
    open_delay_test(play);
    SDL_Event repeat = key(SDLK_ESCAPE, true);
    repeat.key.repeat = true;
    for (const SDL_Event& event : {key(SDLK_ESCAPE, true), repeat, repeat}) {
        send_event(*play.game.game, event, 1.0F);
        play.run_frame();
    }
    CHECK(play.game.shows("start-test"));
    send_event(*play.game.game, gamepad_button(SDL_GAMEPAD_BUTTON_EAST, true), 1.0F);
    play.run_frame();
    CHECK(play.game.shows("play"));
}
