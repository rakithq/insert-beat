// The keyboard, the mouse and the gamepad.
#pragma once

#include "game/game.hpp"
#include "rakit_ui.h"

#include <SDL3/SDL_events.h>

namespace insert_beat::app {

// Gives an event of the window to the game, with the time at which the player
// did it. Other events do nothing. SDL gives the mouse in window points, and the
// UI has pixels: `pixel_density` is the number of pixels in one point.
void send_event(const game::Game& game, const SDL_Event& event, float pixel_density) noexcept;

// Stops the click of an accept key or button that is down now. The focus stays.
void cancel_press(rkui_context* ui) noexcept;

} // namespace insert_beat::app
