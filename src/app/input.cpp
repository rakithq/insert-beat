#include "app/input.hpp"

#include "game/game.hpp"
#include "rakit_ui.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>

namespace insert_beat::app {

namespace {

void send_key(rkui_context* ui, const SDL_KeyboardEvent& event) noexcept {
    if (event.key == SDLK_RETURN || event.key == SDLK_KP_ENTER || event.key == SDLK_SPACE) {
        rkui_accept(ui, event.down ? 1 : 0, nullptr);
        return;
    }
    if (!event.down) {
        return;
    }
    switch (event.key) {
    case SDLK_UP:
        rkui_navigate(ui, RKUI_NAV_UP, nullptr);
        break;
    case SDLK_DOWN:
        rkui_navigate(ui, RKUI_NAV_DOWN, nullptr);
        break;
    case SDLK_LEFT:
        rkui_navigate(ui, RKUI_NAV_LEFT, nullptr);
        break;
    case SDLK_RIGHT:
        rkui_navigate(ui, RKUI_NAV_RIGHT, nullptr);
        break;
    case SDLK_ESCAPE:
        // A held key must not go back through two screens.
        if (!event.repeat) {
            rkui_back(ui, nullptr);
        }
        break;
    case SDLK_TAB:
        rkui_navigate(ui, (event.mod & SDL_KMOD_SHIFT) != 0 ? RKUI_NAV_PREVIOUS : RKUI_NAV_NEXT,
                      nullptr);
        break;
    default:
        break;
    }
}

void send_gamepad_button(rkui_context* ui, const SDL_GamepadButtonEvent& event) noexcept {
    if (event.button == SDL_GAMEPAD_BUTTON_SOUTH) {
        rkui_accept(ui, event.down ? 1 : 0, nullptr);
        return;
    }
    if (!event.down) {
        return;
    }
    switch (event.button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        rkui_navigate(ui, RKUI_NAV_UP, nullptr);
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        rkui_navigate(ui, RKUI_NAV_DOWN, nullptr);
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        rkui_navigate(ui, RKUI_NAV_LEFT, nullptr);
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        rkui_navigate(ui, RKUI_NAV_RIGHT, nullptr);
        break;
    case SDL_GAMEPAD_BUTTON_EAST:
        rkui_back(ui, nullptr);
        break;
    default:
        break;
    }
}

} // namespace

void send_event(const game::Game& game, const SDL_Event& event, float pixel_density) noexcept {
    game.set_press_time(event.common.timestamp);
    rkui_context* const ui = game.ui();
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        send_key(ui, event.key);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        send_gamepad_button(ui, event.gbutton);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        rkui_pointer_move(ui, event.motion.x * pixel_density, event.motion.y * pixel_density,
                          nullptr);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT) {
            rkui_pointer_move(ui, event.button.x * pixel_density, event.button.y * pixel_density,
                              nullptr);
            rkui_pointer_button(ui, RKUI_POINTER_BUTTON_PRIMARY, event.button.down ? 1 : 0,
                                nullptr);
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        // One step of the wheel, in points.
        constexpr float step = 100.0F;
        // The UI counts from the top, and SDL counts away from the player.
        rkui_pointer_wheel(ui, event.wheel.x * step * pixel_density,
                           -event.wheel.y * step * pixel_density, nullptr);
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        rkui_pointer_leave(ui, nullptr);
        break;
    default:
        break;
    }
}

void cancel_press(rkui_context* ui) noexcept {
    // A move of the focus stops the click.
    rkui_element focus = 0;
    rkui_get_focus(ui, &focus);
    rkui_set_focus(ui, 0);
    rkui_set_focus(ui, focus);
}

} // namespace insert_beat::app
