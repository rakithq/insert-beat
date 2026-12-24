#include "game/game.hpp"

#include "game/fight_screen.hpp"
#include "game/screen.hpp"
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
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
    const bool ok = game->create_audio() && game->create_ui() &&
                    (game->options_.start_with_fight ? game->open_fight() : game->open_title());
    return ok ? std::move(game) : nullptr;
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
    texts_ = Texts(std::string_view(static_cast<const char*>(data), size), options_.log);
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
    // A card that is dark or on its way to the claw fades as one picture.
    constexpr std::size_t group_memory = std::size_t{64} * 1024 * 1024;
    desc.group_memory_limit = group_memory;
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
    constexpr std::string_view text = "text";
    if (rkui_register_function(context, text.data(), text.size(), on_text, this) != RKUI_OK) {
        return fail("cannot register the functions of the UI");
    }
    return true;
}

// Two screens can have the same names in the UI, so the old screen goes first.
bool Game::open_title() {
    screen_.reset();
    screen_ = TitleScreen::create(ui(), options_.assets_folder);
    return screen_ != nullptr || fail("cannot load the title screen");
}

bool Game::open_fight() {
    screen_.reset();
    screen_ = FightScreen::create(ui(), options_.assets_folder, options_.seed++);
    return screen_ != nullptr || fail("cannot load the fight");
}

bool Game::change_screen() {
    switch (screen_->choice()) {
    case Choice::none:
    case Choice::quit:
        return true;
    case Choice::fight:
        return open_fight();
    case Choice::title:
        return open_title();
    }
    return true;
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
    const std::optional<std::string_view> text = game.texts_.find({key, key_length});
    if (!text) {
        return RKUI_ERROR_INVALID_ARGUMENT;
    }
    *out_text = text->data();
    *out_text_length = text->size();
    return RKUI_OK;
}

// text(part, part, ..., number, ...) in the HTML: the parts together are the key
// of the text, and the numbers go to its {} marks.
void Game::on_text(void* user_data, const rkui_call* call) {
    auto& game = *static_cast<Game*>(user_data);
    std::string key;
    std::vector<int> numbers;
    for (const rkui_value& value : std::span(call->arguments, call->argument_count)) {
        if (value.type == RKUI_VALUE_STRING) {
            key.append(value.string, value.string_length);
        } else if (value.type == RKUI_VALUE_NUMBER) {
            numbers.push_back(static_cast<int>(value.number));
        }
    }
    if (!game.texts_.find(key) && game.missing_texts_.insert(key).second) {
        game.options_.log(std::format("the language file has no text for {}", key));
    }
    game.text_result_ = game.texts_.fill(key, numbers);
    call->result->type = RKUI_VALUE_STRING;
    call->result->string = game.text_result_.data();
    call->result->string_length = game.text_result_.size();
}

bool Game::update(float width, float height, float delta_time) {
    if (screen_ == nullptr || !change_screen()) {
        return false;
    }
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
