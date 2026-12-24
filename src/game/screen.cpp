#include "game/screen.hpp"

#include "rakit_ui.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace insert_beat::game {

rkui_binding make_binding(rkui_binding_type type, const void* data) noexcept {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = type;
    binding.data = data;
    return binding;
}

Screen::Screen(rkui_context* ui, std::string_view model)
    : ui_(ui), complete_(rkui_model_create(ui, model.data(), model.size(), &model_) == RKUI_OK) {}

Screen::~Screen() {
    rkui_document_unload(ui_, document_);
    rkui_model_destroy(ui_, model_);
    for (const std::string& name : functions_) {
        rkui_register_function(ui_, name.data(), name.size(), nullptr, nullptr);
    }
}

void Screen::bind(std::string_view name, const std::int32_t* value) {
    bind(name, make_binding(RKUI_BINDING_INT32, value));
}

void Screen::bind(std::string_view name, const float* value) {
    bind(name, make_binding(RKUI_BINDING_FLOAT, value));
}

void Screen::bind(std::string_view name, const bool* value) {
    bind(name, make_binding(RKUI_BINDING_BOOLEAN, value));
}

void Screen::bind(std::string_view name, const char* value) {
    bind(name, make_binding(RKUI_BINDING_STRING, value));
}

void Screen::bind(std::string_view name, const rkui_list& list) {
    rkui_binding binding = make_binding(RKUI_BINDING_LIST, nullptr);
    binding.list = list;
    bind(name, binding);
}

void Screen::bind(std::string_view name, const rkui_binding& binding) {
    complete_ =
        rkui_model_bind(ui_, model_, name.data(), name.size(), &binding) == RKUI_OK && complete_;
}

void Screen::add_function(std::string_view name, rkui_function function, void* user_data) {
    complete_ =
        rkui_register_function(ui_, name.data(), name.size(), function, user_data) == RKUI_OK &&
        complete_;
    functions_.emplace_back(name);
}

bool Screen::load(const std::string& path) {
    return complete_ && rkui_document_load(ui_, path.data(), path.size(), &document_) == RKUI_OK;
}

bool Screen::update(float delta_time) {
    advance(delta_time);
    rkui_element focus = 0;
    if (rkui_update(ui_, delta_time) != RKUI_OK || rkui_get_focus(ui_, &focus) != RKUI_OK) {
        return false;
    }
    if (focus != 0) {
        return true;
    }
    const std::string id = focus_target();
    if (id.empty()) {
        return true;
    }
    // The second update shows the focus in this frame.
    return rkui_document_find_element_by_id(ui_, document_, id.data(), id.size(), &focus) ==
               RKUI_OK &&
           rkui_set_focus(ui_, focus) == RKUI_OK && rkui_update(ui_, 0.0F) == RKUI_OK;
}

} // namespace insert_beat::game
