#include "game/game.hpp"

#include "rakit_audio.h"
#include "rakit_audio_desktop.h"
#include "rakit_ui.h"
#include "rakit_ui_desktop.h"

#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::game {

namespace {

// The two libraries have the same allocator interface with their own type for
// the memory tag.
template <class Tag>
void* allocate(void* /*user_data*/, std::size_t size, std::size_t alignment, Tag /*tag*/) {
    return ::operator new(size, std::align_val_t{alignment}, std::nothrow);
}

template <class Tag>
void deallocate(void* /*user_data*/, void* memory, std::size_t /*size*/, std::size_t alignment,
                Tag /*tag*/) {
    ::operator delete(memory, std::align_val_t{alignment});
}

// Both libraries have the same fields in their diagnostics. The user data is
// the log of the game.
template <class Diagnostic> void report(void* user_data, const Diagnostic* diagnostic) {
    const auto& log = *static_cast<const std::function<void(std::string_view)>*>(user_data);
    log(std::format("{}:{}:{}: {}", std::string_view(diagnostic->file, diagnostic->file_length),
                    diagnostic->line, diagnostic->column,
                    std::string_view(diagnostic->message, diagnostic->message_length)));
}

} // namespace

std::unique_ptr<Game> Game::create(GameOptions options) {
    std::unique_ptr<Game> game(new Game(std::move(options)));
    if (!game->create_audio() || !game->create_ui()) {
        return nullptr;
    }
    return game;
}

bool Game::create_audio() {
    const std::string folder = options_.assets_folder + "audio";
    rkau_desktop_files* files = nullptr;
    if (rkau_desktop_files_create(folder.data(), folder.size(), &files) != RKAU_OK) {
        return fail("cannot make the audio files interface");
    }
    audio_files_.reset(files);

    rkau_context_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.version = RKAU_VERSION;
    desc.sample_rate = options_.sample_rate;
    desc.channel_count = options_.channel_count;
    desc.allocator.allocate = allocate;
    desc.allocator.deallocate = deallocate;
    desc.diagnostics.user_data = &options_.log;
    desc.diagnostics.report = report;
    rkau_context* context = nullptr;
    if (rkau_desktop_files_get_interface(files, &desc.files) != RKAU_OK ||
        rkau_context_create(&desc, &context) != RKAU_OK) {
        return fail("cannot make the audio context");
    }
    audio_.reset(context);

    constexpr std::string_view events = "events.toml";
    if (rkau_event_file_load(context, events.data(), events.size()) != RKAU_OK) {
        return fail("cannot load the sound events");
    }
    return true;
}

bool Game::create_ui() {
    rkui_context_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.version = RKUI_VERSION;
    desc.allocator.allocate = allocate;
    desc.allocator.deallocate = deallocate;
    desc.diagnostics.user_data = &options_.log;
    desc.diagnostics.report = report;
    desc.textures = options_.textures;
    desc.sounds.user_data = this;
    desc.sounds.play = on_sound;
    rkui_context* context = nullptr;
    if (rkui_desktop_get_file_interface(&desc.files) != RKUI_OK ||
        rkui_context_create(&desc, &context) != RKUI_OK) {
        return fail("cannot make the UI context");
    }
    ui_.reset(context);

    if (!register_function("quit", on_quit) ||
        !register_function("show_not_ready", on_show_not_ready)) {
        return fail("cannot register the functions of the UI");
    }

    constexpr std::string_view model_name = "title";
    constexpr std::string_view value_name = "not_ready";
    rkui_model model = 0;
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_BOOLEAN;
    binding.data = &not_ready_;
    if (rkui_model_create(context, model_name.data(), model_name.size(), &model) != RKUI_OK ||
        rkui_model_bind(context, model, value_name.data(), value_name.size(), &binding) !=
            RKUI_OK) {
        return fail("cannot make the data model of the title screen");
    }

    const std::string path = options_.assets_folder + "ui/title.html";
    if (rkui_document_load(context, path.data(), path.size(), &title_) != RKUI_OK) {
        return fail("cannot load the title screen");
    }

    // The keyboard and the gamepad start at the first button. A button can get
    // the focus only after an update gave it a box.
    constexpr std::string_view first = "play";
    rkui_element button = 0;
    if (rkui_update(context, 0.0F) != RKUI_OK ||
        rkui_document_find_element_by_id(context, title_, first.data(), first.size(), &button) !=
            RKUI_OK ||
        rkui_set_focus(context, button) != RKUI_OK) {
        return fail("cannot set the focus of the title screen");
    }
    return true;
}

bool Game::register_function(std::string_view name, rkui_function function) {
    return rkui_register_function(ui(), name.data(), name.size(), function, this) == RKUI_OK;
}

// A sound name in a style sheet is the name of a sound event.
void Game::on_sound(void* user_data, const rkui_sound* sound) {
    const auto& game = *static_cast<const Game*>(user_data);
    rkau_event_id event = 0;
    rkau_result result = rkau_event_find(game.audio(), sound->name, sound->name_length, &event);
    if (result == RKAU_OK) {
        result = rkau_event_play(game.audio(), event, nullptr);
    }
    // With no audio device no sound ends, so the pool gets full. The player
    // hears nothing there, so a sound that does not start is no problem.
    if (result != RKAU_OK && result != RKAU_ERROR_POOL_FULL) {
        game.options_.log(std::format("cannot play the sound {}",
                                      std::string_view(sound->name, sound->name_length)));
    }
}

void Game::on_quit(void* user_data, const rkui_call* /*call*/) {
    static_cast<Game*>(user_data)->wants_quit_ = true;
}

void Game::on_show_not_ready(void* user_data, const rkui_call* /*call*/) {
    static_cast<Game*>(user_data)->not_ready_ = true;
}

bool Game::update(float width, float height, float delta_time) {
    rkui_viewport viewport{};
    viewport.struct_size = sizeof(viewport);
    viewport.width = width;
    viewport.height = height;
    if (rkui_set_viewport(ui(), &viewport) != RKUI_OK || rkui_update(ui(), delta_time) != RKUI_OK) {
        return fail("cannot update the UI");
    }
    if (rkau_context_update(audio(), delta_time) != RKAU_OK) {
        return fail("cannot update the audio");
    }
    return true;
}

bool Game::fail(std::string_view problem) const {
    options_.log(problem);
    return false;
}

} // namespace insert_beat::game
