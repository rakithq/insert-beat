#include "game/game.hpp"

#include "game/title_screen.hpp"
#include "rakit_audio.h"
#include "rakit_audio_desktop.h"
#include "rakit_ui.h"
#include "rakit_ui_desktop.h"

#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <new>
#include <optional>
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

bool Game::load_texts(const rkui_file_interface& files) {
    const std::string path = options_.assets_folder + "text/en.txt";
    const void* data = nullptr;
    std::size_t size = 0;
    if (files.load(files.user_data, path.data(), path.size(), &data, &size) != RKUI_OK) {
        return fail("cannot load the language file");
    }
    texts_.emplace(std::string_view(static_cast<const char*>(data), size), options_.log);
    files.release(files.user_data, data, size);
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
    desc.localization.user_data = this;
    desc.localization.lookup = on_look_up_text;
    if (rkui_desktop_get_file_interface(&desc.files) != RKUI_OK) {
        return fail("cannot make the UI files interface");
    }
    if (!load_texts(desc.files)) {
        return false;
    }
    rkui_context* context = nullptr;
    if (rkui_context_create(&desc, &context) != RKUI_OK) {
        return fail("cannot make the UI context");
    }
    ui_.reset(context);

    screen_ = TitleScreen::create(context, options_.assets_folder);
    return screen_ != nullptr || fail("cannot load the title screen");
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

// The game has one language, so it does not read the language of the UI.
rkui_result Game::on_look_up_text(void* user_data, const char* key, std::size_t key_length,
                                  const char* /*language*/, std::size_t /*language_length*/,
                                  const char** out_text, std::size_t* out_text_length) {
    const auto& game = *static_cast<const Game*>(user_data);
    const std::optional<std::string_view> text = game.texts_->find({key, key_length});
    if (!text) {
        return RKUI_ERROR_INVALID_ARGUMENT;
    }
    *out_text = text->data();
    *out_text_length = text->size();
    return RKUI_OK;
}

bool Game::update(float width, float height, float delta_time) {
    rkui_viewport viewport{};
    viewport.struct_size = sizeof(viewport);
    viewport.width = width;
    viewport.height = height;
    if (rkui_set_viewport(ui(), &viewport) != RKUI_OK || !screen_->update(delta_time)) {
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
