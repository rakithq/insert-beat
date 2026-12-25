// How a card and the other items of a list go to the HTML.
#pragma once

#include "rakit_ui.h"
#include "rules/cards.hpp"

#include <cstdint>
#include <string_view>

namespace insert_beat::game {

// These give an item of a list a value, during the bind_item function of the list.
void bind_value(rkui_item* item, std::string_view name, std::int32_t value);
void bind_value(rkui_item* item, std::string_view name, float value);
void bind_value(rkui_item* item, std::string_view name, bool value);
// `value` ends with a zero.
void bind_value(rkui_item* item, std::string_view name, const char* value);

// The class of the kind in cards.css.
[[nodiscard]] const char* name_of(rules::CardKind kind) noexcept;

// All values that the HTML of a card needs. `powers` are the ones that change the
// numbers of the card in a fight.
void bind_card(rkui_item* item, const rules::Card& card, const rules::Powers& powers = {});

} // namespace insert_beat::game
