#include "game/fight_screen.hpp"

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::game {

namespace {

constexpr std::int32_t most_player_health = rules::most_health;
constexpr std::int32_t most_enemy_health = rules::enemies::claw_machine.health;

void bind_value(rkui_item* item, std::string_view name, rkui_binding_type type, const void* data) {
    const rkui_binding binding = make_binding(type, data);
    rkui_item_bind(item, name.data(), name.size(), &binding);
}

void bind_value(rkui_item* item, std::string_view name, std::int32_t value) {
    bind_value(item, name, RKUI_BINDING_INT32, &value);
}

void bind_value(rkui_item* item, std::string_view name, float value) {
    bind_value(item, name, RKUI_BINDING_FLOAT, &value);
}

void bind_value(rkui_item* item, std::string_view name, bool value) {
    bind_value(item, name, RKUI_BINDING_BOOLEAN, &value);
}

// `value` ends with a zero.
void bind_value(rkui_item* item, std::string_view name, const char* value) {
    bind_value(item, name, RKUI_BINDING_STRING, value);
}

// The seconds of the steps. The player must be able to follow the enemy.
constexpr float step_time = 0.5F;
// fight.css has the same time.
constexpr float take_time = 0.8F;
// The last number of the fight shows before the choices. So a player who
// presses fast does not choose one of them by accident.
constexpr float end_time = 1.2F;
// The layers of the music over its drums.
constexpr int all_layers = 3;
// Two bars of the music with the tempo in events.toml.
constexpr float overdrive_time = 4.0F;
// The seconds that the verdict on a card and the four lamps of an overdrive show.
constexpr float verdict_time = 0.8F;
// The seconds that the number of a hit shows. fight.css has the same time.
constexpr float hit_time = 0.9F;

const char* name_of(rules::CardKind kind) noexcept {
    switch (kind) {
    case rules::CardKind::attack:
        return "attack";
    case rules::CardKind::defence:
        return "defence";
    case rules::CardKind::rhythm:
        return "rhythm";
    }
    return "";
}

// The sound event of a card.
std::string_view sound_of(rules::CardKind kind) noexcept {
    switch (kind) {
    case rules::CardKind::attack:
        return "hit";
    case rules::CardKind::defence:
        return "block";
    case rules::CardKind::rhythm:
        return "metronome";
    }
    return "";
}

float percent(int part, int whole) noexcept {
    constexpr float all = 100.0F;
    return all * static_cast<float>(part) / static_cast<float>(whole);
}

void bind_card(rkui_item* item, const rules::Card& card) {
    bind_value(item, "id", card.id);
    bind_value(item, "kind", name_of(card.kind));
    bind_value(item, "energy", card.energy);
    // The number in the text of the card.
    bind_value(item, "amount", card.kind == rules::CardKind::attack ? card.damage : card.block);
    // One of these is the bonus of the card, and the others are 0.
    bind_value(item, "bonus", card.bonus.damage + card.bonus.block + card.bonus.cards);
}

const char* verdict_on(const rules::PlayedCard& played) noexcept {
    if (played.overdrive) {
        return "overdrive";
    }
    return played.on_beat ? "on_beat" : "missed";
}

} // namespace

// The places of the numbers are fixed, so that each number keeps its own
// animation.
rkui_list FightScreen::make_hit_list(std::vector<Hit>& hits) {
    rkui_list list{};
    list.user_data = &hits;
    list.count = [](void* user_data) {
        return static_cast<std::uint32_t>(static_cast<const std::vector<Hit>*>(user_data)->size());
    };
    list.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const Hit& hit = (*static_cast<const std::vector<Hit>*>(user_data))[place];
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "damage", hit.damage);
        bind_value(item, "shows", hit.time_left > 0.0F);
    };
    return list;
}

// The marks run to the ring from both sides. Each one is one beat behind the one
// before it, so the nearest one reaches the ring on the beat.
rkui_list FightScreen::make_mark_list() {
    static constexpr std::uint32_t marks_on_a_side = 4;
    rkui_list list{};
    list.user_data = this;
    list.count = [](void* screen) {
        return static_cast<const FightScreen*>(screen)->beat_ ? 2 * marks_on_a_side : 0;
    };
    list.bind_item = [](void* screen, std::uint32_t place, rkui_item* item) {
        // Both in rem. fight.css has the size of the ring.
        constexpr float ring = 1.2F;
        constexpr float beat_width = 4.0F;
        const std::uint32_t place_on_side = place / 2;
        const float beats = static_cast<float>(place_on_side + 1) -
                            static_cast<const FightScreen*>(screen)->beat_.value_or(0.0F);
        const float side = place % 2 == 0 ? 1.0F : -1.0F;
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "x", side * (ring + (beat_width * beats)));
        bind_value(item, "opacity", 1.0F - (beats / static_cast<float>(marks_on_a_side)));
    };
    return list;
}

std::unique_ptr<Screen> FightScreen::create(rkui_context* ui, Audio& audio,
                                            const std::string& assets_folder, std::uint64_t seed) {
    std::unique_ptr<FightScreen> screen(new FightScreen(ui, audio, seed));
    return screen->load(assets_folder + "ui/fight.html") ? std::move(screen) : nullptr;
}

FightScreen::FightScreen(rkui_context* ui, Audio& audio, std::uint64_t seed)
    : Screen(ui, "fight"), audio_(&audio), fight_(seed), shown_(fight_.state()) {
    bind_values();
    bind_lists();
    add_functions();
}

void FightScreen::bind_values() {
    bind("player_health", &shown_.player_health);
    bind("most_player_health", &most_player_health);
    bind("player_percent", &player_percent_);
    bind("block", &shown_.block);
    bind("energy", &shown_.energy);
    bind("cards", &cards_);
    bind("cards_left", &shown_.cards_left);
    bind("enemy_health", &enemy_health_);
    bind("most_enemy_health", &most_enemy_health);
    bind("enemy_percent", &enemy_percent_);
    bind("next_damage", &shown_.next_action.damage);
    bind("next_grab", &shown_.next_action.grab);
    bind("next_on_beat", &shown_.next_on_beat);
    bind("lamps", &lamps_);
    bind("beat_rests", &beat_rests_);
    bind("ring_glow", &ring_glow_);
    bind("ring_size", &ring_size_);
    bind("players_turn", &players_turn_);
    bind("above_end_turn", above_end_turn_.data());
    bind("enemy_hits", &enemy_hits_);
    bind("enemy_takes", &enemy_takes_);
    bind("over", &over_);
    bind("won", &won_);
}

void FightScreen::bind_lists() {
    rkui_list hand{};
    hand.user_data = this;
    hand.count = [](void* screen) {
        return static_cast<std::uint32_t>(
            static_cast<const FightScreen*>(screen)->shown_.hand.size());
    };
    hand.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const auto& screen = *static_cast<const FightScreen*>(user_data);
        const rules::Card& card = screen.shown_.hand[place];
        bind_card(item, card);
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "chosen", screen.chosen_ == place);
        bind_value(item, "taken", screen.taken_ == place);
        bind_value(item, "costly", !screen.can_pay(card));
        bind_value(item, "locked", screen.step_ != Step::player || !screen.can_pay(card));
        // The hand is a light fan: the cards at its ends turn and go down.
        // With more than 5 cards, the ends stay where they are with 5.
        constexpr float degrees = 2.0F;
        constexpr float drop = 0.1F;
        constexpr float most_from_middle = 2.0F;
        const float middle = static_cast<float>(screen.shown_.hand.size() - 1) / 2.0F;
        const float from_middle = (static_cast<float>(place) - middle) * most_from_middle /
                                  std::max(middle, most_from_middle);
        bind_value(item, "angle", degrees * from_middle);
        bind_value(item, "drop", drop * from_middle * from_middle);
    };
    bind("hand", hand);

    // A list with one card or none.
    rkui_list held{};
    held.user_data = this;
    held.count = [](void* screen) {
        return static_cast<const FightScreen*>(screen)->shown_.held_card ? 1U : 0U;
    };
    held.bind_item = [](void* screen, std::uint32_t /*place*/, rkui_item* item) {
        if (const auto& card = static_cast<const FightScreen*>(screen)->shown_.held_card) {
            bind_card(item, *card);
        }
    };
    bind("held", held);

    // A list with the verdict or nothing.
    rkui_list verdict{};
    verdict.user_data = this;
    verdict.count = [](void* screen) {
        return static_cast<const FightScreen*>(screen)->verdict_shows_ ? 1U : 0U;
    };
    verdict.bind_item = [](void* screen, std::uint32_t /*place*/, rkui_item* item) {
        bind_value(item, "name", static_cast<const FightScreen*>(screen)->verdict_);
    };
    bind("verdicts", verdict);
    bind("marks", make_mark_list());

    bind("hits_on_enemy", make_hit_list(hits_on_enemy_));
    bind("hits_on_player", make_hit_list(hits_on_player_));
}

void FightScreen::add_functions() {
    add_function(
        "press_card",
        [](void* screen, const rkui_call* call) {
            if (call->argument_count == 1 && call->arguments[0].number >= 0.0) {
                static_cast<FightScreen*>(screen)->press_card(
                    static_cast<std::size_t>(call->arguments[0].number));
            }
        },
        this);
    add_function(
        "end_turn",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<FightScreen*>(screen)->end_turn();
        },
        this);
    add_function(
        "put_down",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<FightScreen*>(screen)->put_down();
        },
        this);
    add_function(
        "play_again",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<FightScreen*>(screen)->choose(Choice::fight);
        },
        this);
    add_function(
        "to_title",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<FightScreen*>(screen)->choose(Choice::title);
        },
        this);
}

void FightScreen::advance(float delta_time) {
    // Before the step, because a new hit starts now and not before this frame.
    const auto run = [delta_time](Hit& hit) { hit.time_left -= delta_time; };
    std::ranges::for_each(hits_on_enemy_, run);
    std::ranges::for_each(hits_on_player_, run);
    if (step_ != Step::player && step_ != Step::enemy_swings && step_ != Step::over) {
        step_time_left_ -= delta_time;
        if (step_time_left_ <= 0.0F) {
            next_step();
        }
    }
    if (step_ == Step::enemy_swings && audio_->is_heard(enemy_sound_)) {
        next_step();
    }
    overdrive_time_left_ = std::max(overdrive_time_left_ - delta_time, 0.0F);
    audio_->set_layers(overdrive_time_left_ > 0.0F ? all_layers : fight_.state().lamps);
    verdict_time_left_ = std::max(verdict_time_left_ - delta_time, 0.0F);
    show_heard_hits();
    show_beat();
    hand_changed_ = false;

    player_percent_ = percent(shown_.player_health, most_player_health);
    enemy_percent_ = percent(enemy_health_, most_enemy_health);
    cards_ = static_cast<std::int32_t>(shown_.hand.size());
    players_turn_ = step_ == Step::player;
    const std::optional<std::size_t> card = nearest_card();
    const std::string above = card ? std::format("#card-{}", *card) : "auto";
    above_end_turn_.fill('\0');
    above.copy(above_end_turn_.data(), above_end_turn_.size() - 1);
    enemy_hits_ = step_ == Step::enemy_hits;
    enemy_takes_ = step_ == Step::enemy_takes;
    over_ = step_ == Step::over;
    won_ = shown_.outcome == rules::Outcome::won;
}

void FightScreen::show_beat() {
    verdict_shows_ = verdict_time_left_ > 0.0F;
    lamps_ = overdrive_shows_ && verdict_shows_ ? rules::cards_for_overdrive : fight_.state().lamps;
    beat_ = audio_->beat_fraction();
    beat_rests_ = !beat_;
    // The ring is bright on the beat and gets dark until the next one. At 120
    // beats per minute, it lights up 2 times in a second. More could hurt people
    // with photosensitive epilepsy.
    const float to_next = beat_ ? 1.0F - *beat_ : 0.0F;
    ring_glow_ = to_next * to_next;
    constexpr float growth = 0.12F;
    ring_size_ = 1.0F + (growth * ring_glow_);
}

void FightScreen::show_heard_hits() {
    enemy_health_ = fight_.state().enemy_health;
    std::erase_if(coming_hits_, [this](ComingHit& hit) {
        if (!audio_->is_heard(hit.sound)) {
            enemy_health_ += hit.damage;
            return false;
        }
        // The number that is the nearest to its end makes room.
        *std::ranges::min_element(hits_on_enemy_, {}, &Hit::time_left) = {
            .damage = hit.damage,
            .time_left = hit_time,
        };
        return true;
    });
}

std::string FightScreen::focus_target() const {
    if (step_ == Step::over) {
        return "play-again";
    }
    if (step_ != Step::player) {
        return {};
    }
    const std::optional<std::size_t> card = nearest_card();
    return card ? std::format("card-{}", *card) : "end-turn";
}

std::optional<std::size_t> FightScreen::nearest_card() const {
    const auto distance = [this](std::size_t place) {
        return std::max(place, last_place_) - std::min(place, last_place_);
    };
    std::optional<std::size_t> nearest;
    for (std::size_t place = 0; place < shown_.hand.size(); ++place) {
        if (can_pay(shown_.hand[place]) && (!nearest || distance(place) < distance(*nearest))) {
            nearest = place;
        }
    }
    return nearest;
}

bool FightScreen::can_pay(const rules::Card& card) const noexcept {
    return card.energy <= shown_.energy;
}

void FightScreen::press_card(std::size_t place) {
    if (step_ != Step::player || hand_changed_) {
        return;
    }
    last_place_ = place;
    if (chosen_ != place) {
        chosen_ = place;
        return;
    }
    chosen_.reset();
    const std::optional<rules::PlayedCard> played = fight_.play(place, audio_->pressed_on_beat());
    if (!played) {
        return;
    }
    hand_changed_ = true;
    shown_ = fight_.state();
    const Audio::Cue sound = audio_->play(sound_of(played->card.kind));
    if (played->damage > 0) {
        coming_hits_.push_back({.sound = sound, .damage = played->damage});
    }
    verdict_ = verdict_on(*played);
    verdict_time_left_ = verdict_time;
    overdrive_shows_ = played->overdrive;
    if (played->overdrive) {
        audio_->play("overdrive");
        overdrive_time_left_ = overdrive_time;
    } else if (!played->on_beat) {
        overdrive_time_left_ = 0.0F;
    }
    if (shown_.outcome != rules::Outcome::open) {
        end_the_fight(end_time);
    }
}

void FightScreen::end_turn() {
    if (step_ != Step::player) {
        return;
    }
    if (const std::optional<rules::EnemyTurn> turn = fight_.end_turn()) {
        enemy_turn_ = *turn;
        chosen_.reset();
        shown_.hand.clear();
        go_to(Step::enemy_waits, step_time);
    }
}

void FightScreen::go_to(Step step, float time) noexcept {
    step_ = step;
    step_time_left_ = time;
}

void FightScreen::end_the_fight(float time) {
    audio_->end_fight_music();
    go_to(Step::ends, time);
}

void FightScreen::next_step() {
    switch (step_) {
    case Step::player:
    case Step::over:
        break;
    case Step::enemy_waits:
        enemy_sound_ = audio_->play("enemy_hit");
        go_to(Step::enemy_swings);
        break;
    case Step::enemy_swings:
        shown_.player_health = fight_.state().player_health;
        shown_.block = 0;
        hits_on_player_.front() = {.damage = enemy_turn_.damage, .time_left = hit_time};
        go_to(Step::enemy_hits, step_time);
        break;
    case Step::enemy_hits:
        if (fight_.state().outcome != rules::Outcome::open) {
            shown_.outcome = fight_.state().outcome;
            end_the_fight(end_time - step_time);
        } else {
            show_new_turn();
        }
        break;
    case Step::enemy_takes:
        taken_.reset();
        shown_ = fight_.state();
        go_to(Step::player);
        break;
    case Step::ends:
        go_to(Step::over);
        break;
    }
}

void FightScreen::show_new_turn() {
    shown_ = fight_.state();
    last_place_ = 0;
    if (!enemy_turn_.taken || !shown_.held_card) {
        go_to(Step::player);
        return;
    }
    // Show the hand from before the grab, so that the player sees the card go.
    taken_ = enemy_turn_.taken;
    shown_.hand.insert(shown_.hand.begin() + static_cast<std::ptrdiff_t>(*taken_),
                       *shown_.held_card);
    shown_.held_card.reset();
    go_to(Step::enemy_takes, take_time);
}

} // namespace insert_beat::game
