#include "game/game.hpp"

#include "game/audio.hpp"
#include "game/choose_card_screen.hpp"
#include "game/continue_screen.hpp"
#include "game/delay_test_screen.hpp"
#include "game/end_screen.hpp"
#include "game/fight_screen.hpp"
#include "game/library_host.hpp"
#include "game/prize_counter_screen.hpp"
#include "game/screen.hpp"
#include "game/settings.hpp"
#include "game/settings_screen.hpp"
#include "game/story_screen.hpp"
#include "game/title_screen.hpp"
#include "game/your_cards_screen.hpp"
#include "rakit_ui.h"
#include "rakit_ui_desktop.h"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::game {

namespace {

// The parts of the result of a fight that the way uses.
struct Result {
    int health = 0;
    int cards_on_beat = 0;
    int overdrives = 0;
};

void win_fight(rules::Way& way, const Result& result) {
    rules::FightState won;
    won.outcome = rules::Outcome::won;
    won.player_health = result.health;
    won.cards_on_beat = result.cards_on_beat;
    won.overdrives = result.overdrives;
    way.end_fight(won);
}

void lose_fight(rules::Way& way) {
    rules::FightState lost;
    lost.outcome = rules::Outcome::lost;
    way.end_fight(lost);
}

void go_to_next_fight(rules::Way& way) {
    way.skip_new_card();
    way.leave_prize_counter();
}

// A game that is already at this screen, for a program that starts there.
rules::Way way_at(FirstScreen screen, std::uint64_t seed, const GameOptions& options) {
    constexpr Result first{.health = 28, .cards_on_beat = 14, .overdrives = 2};
    constexpr Result second{.health = 24, .cards_on_beat = 17, .overdrives = 3};
    constexpr Result third{.health = 31, .cards_on_beat = 22, .overdrives = 4};
    rules::Way way(seed, options.pack, options.pack_order);
    if (screen == FirstScreen::story) {
        return way;
    }
    win_fight(way, first);
    if (screen == FirstScreen::prize_counter) {
        way.skip_new_card();
    } else if (screen == FirstScreen::try_again) {
        go_to_next_fight(way);
        lose_fight(way);
    } else if (screen == FirstScreen::end) {
        go_to_next_fight(way);
        win_fight(way, second);
        go_to_next_fight(way);
        lose_fight(way);
        way.try_again();
        win_fight(way, third);
    }
    return way;
}

} // namespace

std::unique_ptr<Game> Game::create(GameOptions options) {
    std::unique_ptr<Game> game(new Game(std::move(options)));
    return game->create_audio() && game->create_ui() ? std::move(game) : nullptr;
}

bool Game::create_audio() {
    audio_ = Audio::create({
        .folder = options_.assets_folder + "audio",
        .sample_rate = options_.sample_rate,
        .channel_count = options_.channel_count,
        .clock = options_.clock,
        .log = options_.log,
    });
    if (audio_ == nullptr) {
        return false;
    }
    audio_->set_settings(settings_);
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

bool Game::open_first_screen() {
    if (options_.first_screen == FirstScreen::title) {
        // With no sound the player cannot do the test. The next start asks again.
        const bool can_test = audio_->device_delay().has_value();
        return !options_.settings && can_test ? open_delay_test(Choice::title) : open_title();
    }
    if (options_.first_screen == FirstScreen::fight || options_.enemy) {
        return open_new_game();
    }
    way_ = std::make_unique<rules::Way>(way_at(options_.first_screen, options_.seed++, options_));
    audio_->start_calm_music();
    if (options_.first_screen == FirstScreen::your_cards) {
        return open_your_cards(YourCardsScreen::Use::look, "your-cards");
    }
    if (options_.first_screen == FirstScreen::end) {
        keep_best_score();
        return open_stop_after_story();
    }
    return open_stop();
}

// Two screens can have the same names in the UI, so the old screen goes first.
bool Game::open_title() {
    screen_.reset();
    screen_ = TitleScreen::create(ui(), options_.assets_folder, options_.best_score);
    return screen_ != nullptr || fail("cannot load the title screen");
}

bool Game::open_new_game() {
    // The old screen can use the old way.
    screen_.reset();
    const std::uint64_t seed = options_.seed++;
    if (options_.enemy) {
        return open_fight(rules::Fight(seed, options_.pack, *options_.enemy, options_.pack_order),
                          nullptr);
    }
    way_ = std::make_unique<rules::Way>(seed, options_.pack, options_.pack_order);
    return open_stop();
}

bool Game::open_stop() {
    const rules::WayState& state = way_->state();
    if (state.stop == rules::Stop::won) {
        // Before the story, so that a player who closes the game there keeps it.
        keep_best_score();
    }
    // A second try has no story: the player knows it.
    const bool new_part = state.stop == rules::Stop::won ||
                          (state.stop == rules::Stop::fight && state.continues == 0);
    return new_part && options_.first_screen != FirstScreen::fight ? open_story()
                                                                   : open_stop_after_story();
}

bool Game::open_story() {
    const rules::WayState& state = way_->state();
    screen_.reset();
    audio_->start_calm_music();
    const char* const part =
        state.stop == rules::Stop::won ? "end" : rules::enemies::all.at(state.fight).id;
    screen_ = StoryScreen::create(ui(), options_.assets_folder, part);
    return screen_ != nullptr || fail("cannot load the story");
}

void Game::keep_best_score() {
    const int score = way_->state().score.total();
    new_best_score_ = score > options_.best_score;
    if (new_best_score_) {
        options_.best_score = score;
        if (options_.save_best_score) {
            options_.save_best_score(score);
        }
    }
}

bool Game::open_stop_after_story() {
    screen_.reset();
    const std::string focus = std::exchange(focus_on_way_, {});
    switch (way_->state().stop) {
    case rules::Stop::new_card:
        screen_ = ChooseCardScreen::create(ui(), *audio_, options_.assets_folder, *way_, focus);
        return screen_ != nullptr || fail("cannot load the choice of a card");
    case rules::Stop::prize_counter:
        screen_ = PrizeCounterScreen::create(ui(), *audio_, options_.assets_folder, *way_, focus);
        return screen_ != nullptr || fail("cannot load the prize counter");
    case rules::Stop::lost:
        screen_ = ContinueScreen::create(ui(), *audio_, options_.assets_folder, *way_);
        return screen_ != nullptr || fail("cannot load the screen after a lost fight");
    case rules::Stop::won:
        screen_ = EndScreen::create(ui(), options_.assets_folder, way_->state().score,
                                    {.score = options_.best_score, .is_new = new_best_score_});
        return screen_ != nullptr || fail("cannot load the end of the game");
    case rules::Stop::fight:
        break;
    }
    return open_fight(way_->make_fight(), way_.get());
}

bool Game::open_fight(rules::Fight fight, rules::Way* way) {
    screen_ = FightScreen::create(ui(), *audio_, options_.assets_folder, std::move(fight), way);
    if (screen_ == nullptr) {
        return fail("cannot load the fight");
    }
    // After the files of the screen, so that they do not make the start late.
    audio_->start_fight_music();
    return true;
}

bool Game::open_your_cards(YourCardsScreen::Use use, std::string_view focus) {
    screen_.reset();
    focus_on_way_ = focus;
    screen_ = YourCardsScreen::create(ui(), *audio_, options_.assets_folder, *way_, use);
    return screen_ != nullptr || fail("cannot load the cards of the player");
}

bool Game::open_settings() {
    screen_.reset();
    screen_ = SettingsScreen::create(ui(), options_.assets_folder, settings_, change_settings());
    return screen_ != nullptr || fail("cannot load the settings screen");
}

bool Game::open_delay_test(Choice next) {
    screen_.reset();
    screen_ = DelayTestScreen::create(ui(), *audio_, options_.assets_folder,
                                      {.settings = settings_, .change = change_settings()}, next);
    return screen_ != nullptr || fail("cannot load the sound delay test");
}

ChangeSettings Game::change_settings() {
    return [this](const Settings& settings) {
        settings_ = settings;
        audio_->set_settings(settings);
        if (options_.save_settings) {
            options_.save_settings(settings);
        }
    };
}

bool Game::change_screen() {
    switch (screen_->choice()) {
    case Choice::none:
    case Choice::quit:
        return true;
    case Choice::new_game:
        return open_new_game();
    case Choice::go_on:
        return open_stop();
    case Choice::after_story:
        return open_stop_after_story();
    case Choice::your_cards:
        return open_your_cards(YourCardsScreen::Use::look, "your-cards");
    case Choice::take_out:
        return open_your_cards(YourCardsScreen::Use::take_out, "take-out");
    case Choice::title:
        audio_->stop_music();
        return open_title();
    case Choice::settings:
        return open_settings();
    case Choice::delay_test:
        return open_delay_test(Choice::settings);
    }
    return true;
}

// A sound name in a style sheet is the name of a sound event.
void Game::on_sound(void* user_data, const rkui_sound* sound) {
    static_cast<const Game*>(user_data)->audio_->play({sound->name, sound->name_length});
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
    if (screen_ == nullptr ? !open_first_screen() : !change_screen()) {
        return false;
    }
    rkui_viewport viewport{};
    viewport.struct_size = sizeof(viewport);
    viewport.width = width;
    viewport.height = height;
    if (rkui_set_viewport(ui(), &viewport) != RKUI_OK || !screen_->update(delta_time)) {
        return fail("cannot update the UI");
    }
    if (!audio_->update(delta_time)) {
        return fail("cannot update the audio");
    }
    return true;
}

bool Game::fail(std::string_view problem) const {
    options_.log(problem);
    return false;
}

} // namespace insert_beat::game
