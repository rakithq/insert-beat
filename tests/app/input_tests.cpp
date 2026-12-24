#include "app/input.hpp"
#include "rakit_test.hpp"
#include "title_screen.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_stdinc.h>

#include <string>

using insert_beat::app::cancel_press;
using insert_beat::app::send_event;
using insert_beat::test::TitleScreen;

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
    TitleScreen title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    send_event(title.game->ui(), key(SDLK_DOWN, true), 1.0F);
    send_event(title.game->ui(), key(SDLK_DOWN, false), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(title.game->ui(), key(SDLK_UP, true), 1.0F);
    CHECK(title.focus() == "play");
    send_event(title.game->ui(), key(SDLK_TAB, true), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(title.game->ui(), key(SDLK_TAB, true, SDL_KMOD_LSHIFT), 1.0F);
    CHECK(title.focus() == "play");
}

TEST_CASE("Enter and Space press the button with the focus") {
    for (const SDL_Keycode accept : {SDLK_RETURN, SDLK_KP_ENTER, SDLK_SPACE}) {
        TitleScreen title;
        REQUIRE(title.game != nullptr);
        REQUIRE(title.update());
        send_event(title.game->ui(), key(SDLK_DOWN, true), 1.0F);
        send_event(title.game->ui(), key(SDLK_DOWN, true), 1.0F);
        send_event(title.game->ui(), key(accept, true), 1.0F);
        // The keyboard repeats a key that is held.
        send_event(title.game->ui(), key(accept, true), 1.0F);
        CHECK(title.playing("ui_press") == 1);
        CHECK(!title.game->wants_quit());
        send_event(title.game->ui(), key(accept, false), 1.0F);
        CHECK(title.game->wants_quit());
    }
}

TEST_CASE("a canceled press does not click, and the next press does") {
    TitleScreen title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    send_event(title.game->ui(), key(SDLK_DOWN, true), 1.0F);
    send_event(title.game->ui(), key(SDLK_DOWN, true), 1.0F);
    send_event(title.game->ui(), key(SDLK_RETURN, true), 1.0F);
    cancel_press(title.game->ui());
    send_event(title.game->ui(), key(SDLK_RETURN, false), 1.0F);
    CHECK(!title.game->wants_quit());
    CHECK(title.focus() == "quit");
    send_event(title.game->ui(), key(SDLK_RETURN, true), 1.0F);
    send_event(title.game->ui(), key(SDLK_RETURN, false), 1.0F);
    CHECK(title.game->wants_quit());
}

TEST_CASE("the d-pad moves the focus and A presses the button") {
    TitleScreen title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    for (int presses = 0; presses < 2; ++presses) {
        send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true), 1.0F);
        send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, false), 1.0F);
    }
    CHECK(title.focus() == "quit");
    send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_UP, true), 1.0F);
    CHECK(title.focus() == "settings");
    send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true), 1.0F);
    send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, true), 1.0F);
    CHECK(!title.game->wants_quit());
    send_event(title.game->ui(), gamepad_button(SDL_GAMEPAD_BUTTON_SOUTH, false), 1.0F);
    CHECK(title.game->wants_quit());
}

// A screen with 2 pixels in a point: the button is at half its pixels.
TEST_CASE("the left mouse button clicks at its place in pixels") {
    TitleScreen title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    const auto [x, y] = title.middle_of("quit");
    send_event(title.game->ui(), mouse_button(SDL_BUTTON_RIGHT, true, x / 2.0F, y / 2.0F), 2.0F);
    send_event(title.game->ui(), mouse_button(SDL_BUTTON_RIGHT, false, x / 2.0F, y / 2.0F), 2.0F);
    CHECK(!title.game->wants_quit());
    send_event(title.game->ui(), mouse_button(SDL_BUTTON_LEFT, true, x / 2.0F, y / 2.0F), 2.0F);
    send_event(title.game->ui(), mouse_button(SDL_BUTTON_LEFT, false, x / 2.0F, y / 2.0F), 2.0F);
    CHECK(title.game->wants_quit());
}

TEST_CASE("the button under the mouse shows it, until the mouse leaves the window") {
    TitleScreen title;
    REQUIRE(title.game != nullptr);
    REQUIRE(title.update());
    const auto [x, y] = title.middle_of("settings");
    const std::string normal = title.background_of("settings");
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x / 2.0F;
    event.motion.y = y / 2.0F;
    send_event(title.game->ui(), event, 2.0F);
    REQUIRE(title.update());
    CHECK(title.background_of("settings") != normal);
    event = SDL_Event{};
    event.type = SDL_EVENT_WINDOW_MOUSE_LEAVE;
    send_event(title.game->ui(), event, 2.0F);
    REQUIRE(title.update());
    CHECK(title.background_of("settings") == normal);
}
