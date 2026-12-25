#include "game/card_view.hpp"

#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"

#include <cstdint>
#include <string_view>

namespace insert_beat::game {

namespace {

void bind_value(rkui_item* item, std::string_view name, rkui_binding_type type, const void* data) {
    const rkui_binding binding = make_binding(type, data);
    rkui_item_bind(item, name.data(), name.size(), &binding);
}

int sum_of(const rules::Powers& powers) noexcept {
    return powers.attack_damage + powers.beat_damage + powers.turn_block;
}

} // namespace

void bind_value(rkui_item* item, std::string_view name, std::int32_t value) {
    bind_value(item, name, RKUI_BINDING_INT32, &value);
}

void bind_value(rkui_item* item, std::string_view name, float value) {
    bind_value(item, name, RKUI_BINDING_FLOAT, &value);
}

void bind_value(rkui_item* item, std::string_view name, bool value) {
    bind_value(item, name, RKUI_BINDING_BOOLEAN, &value);
}

void bind_value(rkui_item* item, std::string_view name, const char* value) {
    bind_value(item, name, RKUI_BINDING_STRING, value);
}

const char* name_of(rules::CardKind kind) noexcept {
    switch (kind) {
    case rules::CardKind::attack:
        return "attack";
    case rules::CardKind::defence:
        return "defence";
    case rules::CardKind::rhythm:
        return "rhythm";
    case rules::CardKind::power:
        return "power";
    }
    return "";
}

void bind_card(rkui_item* item, const rules::Card& card, const rules::Powers& powers) {
    bind_value(item, "id", card.id);
    bind_value(item, "kind", name_of(card.kind));
    bind_value(item, "energy", card.energy);
    // The numbers in the text of the card. An attack has its damage and its hits.
    // Each other card has one number or none, so all others in the sum are 0.
    const bool attacks = card.kind == rules::CardKind::attack;
    bind_value(item, "amount",
               attacks ? rules::hit_damage(card, powers)
                       : card.block + card.health + card.cards + sum_of(card.powers));
    bind_value(item, "hits", card.hits);
    // One of these is the bonus of the card, and the others are 0.
    const rules::Bonus& bonus = card.bonus;
    bind_value(item, "bonus",
               bonus.damage + bonus.hits + bonus.block + bonus.health + bonus.cards + bonus.energy +
                   sum_of(bonus.powers));
}

} // namespace insert_beat::game
