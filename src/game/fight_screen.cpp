#include "game/fight_screen.hpp"

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <array>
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
// The seconds from one hit to the next one when no music plays: the hits of a card
// and the ones of the enemy.
constexpr float quarter_beat = 0.125F;
constexpr float whole_beat = 0.5F;
// The seconds that the machine is near the player at each hit. It is less than a
// beat, so the player sees each jump.
constexpr float jump_time = 0.3F;
constexpr float wake_time = 1.6F;

// The names of the arrows of the four beats in a bar.
constexpr std::array<const char*, rules::beats_in_a_bar> arrow_names{"left", "down", "up", "right"};

// Tells if the next hit can start its sound `seconds` after the sound of the hit
// before it. With music, the next sound waits for its own place on the beat, but it
// can start only after the one before it. `pause` is the time with no music.
bool can_follow(const Audio& audio, Audio::Cue& sound, float seconds, float pause) {
    // The next hit does not wait for longer when the audio device takes no sound any
    // more.
    constexpr float more_wait = 0.5F;
    return sound.on_music ? audio.has_started(sound) || seconds >= pause + more_wait
                          : seconds >= pause;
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

// The sound event of a card.
std::string_view sound_of(rules::CardKind kind) noexcept {
    switch (kind) {
    case rules::CardKind::attack:
        return "hit";
    case rules::CardKind::defence:
        return "block";
    case rules::CardKind::rhythm:
        return "metronome";
    case rules::CardKind::power:
        return "power";
    }
    return "";
}

int sum_of(const rules::Powers& powers) noexcept {
    return powers.attack_damage + powers.beat_damage + powers.turn_block;
}

float percent(int part, int whole) noexcept {
    constexpr float all = 100.0F;
    return all * static_cast<float>(part) / static_cast<float>(whole);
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

const char* verdict_on(const rules::PlayedCard& played, Audio::Press press) noexcept {
    if (played.overdrive) {
        return "overdrive";
    }
    if (played.on_beat) {
        return "on_beat";
    }
    return press == Audio::Press::on_dark_beat ? "dark_beat" : "missed";
}

} // namespace

// The places of the numbers are fixed, so that each number keeps its own
// animation.
rkui_list FightScreen::make_number_list(std::vector<Number>& numbers) {
    rkui_list list{};
    list.user_data = &numbers;
    list.count = [](void* user_data) {
        return static_cast<std::uint32_t>(
            static_cast<const std::vector<Number>*>(user_data)->size());
    };
    list.bind_item = [](void* user_data, std::uint32_t place, rkui_item* item) {
        const Number& number = (*static_cast<const std::vector<Number>*>(user_data))[place];
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "amount", number.amount);
        bind_value(item, "from_bass", number.from_bass);
        bind_value(item, "shows", number.time_left > 0.0F);
    };
    return list;
}

void FightScreen::show_number(std::vector<Number>& numbers, int amount, bool from_bass) {
    *std::ranges::min_element(numbers, {}, &Number::time_left) = {
        .amount = amount,
        .from_bass = from_bass,
        .time_left = hit_time,
    };
}

rkui_list FightScreen::make_effect_list() {
    rkui_list list{};
    list.user_data = this;
    list.count = [](void* screen) {
        return static_cast<std::uint32_t>(static_cast<const FightScreen*>(screen)->effects_.size());
    };
    list.bind_item = [](void* screen, std::uint32_t place, rkui_item* item) {
        const Effect& effect = static_cast<const FightScreen*>(screen)->effects_[place];
        bind_value(item, "id", effect.card->id);
        bind_value(item, "kind", name_of(effect.card->kind));
        bind_value(item, "amount", effect.amount);
    };
    return list;
}

void FightScreen::show_effects() {
    effects_.clear();
    const rules::Powers& powers = shown_.powers;
    if (powers.attack_damage > 0) {
        effects_.push_back({.card = &rules::cards::high_score, .amount = powers.attack_damage});
    }
    if (powers.beat_damage > 0) {
        effects_.push_back({.card = &rules::cards::bass_boost, .amount = powers.beat_damage});
    }
    if (powers.turn_block > 0) {
        effects_.push_back({.card = &rules::cards::neon_glow, .amount = powers.turn_block});
    }
    if (shown_.lamps_safe) {
        effects_.push_back({.card = &rules::cards::hold_the_note});
    }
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
        // A dark mark is also smaller. fight.css has its size.
        constexpr float dark = 0.6F;
        const auto& fight = *static_cast<const FightScreen*>(screen);
        const Audio::Beat now = fight.beat_.value_or(Audio::Beat{});
        const std::uint32_t beats_away = (place / 2) + 1;
        const float beats = static_cast<float>(beats_away) - now.fraction;
        const float side = place % 2 == 0 ? 1.0F : -1.0F;
        const std::size_t beat = (now.place + beats_away) % rules::beats_in_a_bar;
        const bool lit = fight.shown_.lit_beats.at(beat);
        bind_value(item, "place", static_cast<std::int32_t>(place));
        bind_value(item, "x", side * (ring + (beat_width * beats)));
        bind_value(item, "opacity",
                   (lit ? 1.0F : dark) * (1.0F - (beats / static_cast<float>(marks_on_a_side))));
        bind_value(item, "arrow", arrow_names.at(beat));
        bind_value(item, "lit", lit);
    };
    return list;
}

rkui_list FightScreen::make_arrow_list() {
    rkui_list list{};
    list.user_data = this;
    list.count = [](void* screen) {
        return static_cast<const FightScreen*>(screen)->has_arrows_
                   ? static_cast<std::uint32_t>(arrow_names.size())
                   : 0U;
    };
    list.bind_item = [](void* screen, std::uint32_t place, rkui_item* item) {
        const auto& fight = *static_cast<const FightScreen*>(screen);
        bind_value(item, "name", arrow_names.at(place));
        bind_value(item, "lit", fight.shown_.lit_beats.at(place));
        bind_value(item, "now", fight.beat_ && fight.beat_->place == place);
    };
    return list;
}

std::unique_ptr<Screen> FightScreen::create(rkui_context* ui, Audio& audio,
                                            const std::string& assets_folder, rules::Fight fight) {
    std::unique_ptr<FightScreen> screen(new FightScreen(ui, audio, std::move(fight)));
    return screen->load(assets_folder + "ui/fight.html") ? std::move(screen) : nullptr;
}

FightScreen::FightScreen(rkui_context* ui, Audio& audio, rules::Fight fight)
    : Screen(ui, "fight"), audio_(&audio), fight_(std::move(fight)), shown_(fight_.state()),
      most_enemy_health_(shown_.enemy_health), has_arrows_(fight_.enemy().lights_two_beats) {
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
    bind("more_energy", &more_energy_);
    bind("cards", &cards_);
    bind("cards_left", &shown_.cards_left);
    bind("enemy_health", &enemy_health_);
    bind("most_enemy_health", &most_enemy_health_);
    bind("enemy_block", &enemy_block_);
    bind("enemy_percent", &enemy_percent_);
    bind("enemy", fight_.enemy().id);
    bind("enemy_awake", &enemy_awake_);
    bind("enemy_wakes", &enemy_wakes_);
    bind("has_arrows", &has_arrows_);
    bind("arrows_count", &arrows_count_);
    bind("next_damage", &next_action_.damage);
    bind("next_hits", &next_action_.hits);
    bind("next_block", &next_action_.block);
    bind("next_grab", &next_action_.grab);
    bind("next_on_beat", &shown_.next_on_beat);
    bind("lamps", &lamps_);
    bind("beat_rests", &beat_rests_);
    bind("ring_glow", &ring_glow_);
    bind("ring_size", &ring_size_);
    bind("players_turn", &players_turn_);
    bind("above_end_turn", above_end_turn_.data());
    bind("enemy_hits", &enemy_hits_);
    bind("machine_jumps", &machine_jumps_);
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
        bind_card(item, card, screen.shown_.powers);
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
            bind_card(item, *card, {});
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
    bind("arrows", make_arrow_list());

    bind("effects", make_effect_list());

    bind("hits_on_enemy", make_number_list(hits_on_enemy_));
    bind("hits_on_player", make_number_list(hits_on_player_));
    bind("new_health", make_number_list(new_health_));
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
    // Before the step, because a new number starts now and not before this frame.
    for (std::vector<Number>* const numbers : {&hits_on_enemy_, &hits_on_player_, &new_health_}) {
        for (Number& number : *numbers) {
            number.time_left -= delta_time;
        }
    }
    // The player sees all hits of the last card before anything else happens.
    if (!hits_come() && step_ != Step::player && step_ != Step::enemy_swings &&
        step_ != Step::over) {
        step_time_left_ -= delta_time;
        if (step_time_left_ <= 0.0F) {
            next_step();
        }
    }
    jump_time_left_ -= delta_time;
    wake_time_left_ -= delta_time;
    if (step_ == Step::enemy_swings) {
        run_enemy_hits(delta_time);
    }
    overdrive_time_left_ = std::max(overdrive_time_left_ - delta_time, 0.0F);
    audio_->set_layers(overdrive_time_left_ > 0.0F ? all_layers : fight_.state().lamps);
    verdict_time_left_ = std::max(verdict_time_left_ - delta_time, 0.0F);
    start_next_hits(delta_time);
    show_heard_hits();
    show_enemy();
    show_beat();
    show_effects();
    hand_changed_ = false;

    player_percent_ = percent(shown_.player_health, most_player_health);
    enemy_percent_ = percent(enemy_health_, most_enemy_health_);
    more_energy_ = std::max(shown_.energy - rules::energy_in_a_turn, 0);
    cards_ = static_cast<std::int32_t>(shown_.hand.size());
    players_turn_ = step_ == Step::player;
    const std::optional<std::size_t> card = nearest_card();
    const std::string above = card ? std::format("#card-{}", *card) : "auto";
    above_end_turn_.fill('\0');
    above.copy(above_end_turn_.data(), above_end_turn_.size() - 1);
    enemy_takes_ = step_ == Step::enemy_takes;
    over_ = step_ == Step::over;
    won_ = shown_.outcome == rules::Outcome::won;
}

void FightScreen::show_beat() {
    verdict_shows_ = verdict_time_left_ > 0.0F;
    lamps_ = overdrive_shows_ && verdict_shows_ ? rules::cards_for_overdrive : fight_.state().lamps;
    beat_ = audio_->beat();
    beat_rests_ = !beat_;
    // The ring is bright on the beat and gets dark until the next one. At 120
    // beats per minute, it lights up 2 times in a second. More could hurt people
    // with photosensitive epilepsy.
    const float to_next = beat_ ? 1.0F - beat_->fraction : 0.0F;
    ring_glow_ = to_next * to_next;
    constexpr float growth = 0.12F;
    ring_size_ = 1.0F + (growth * ring_glow_);
}

void FightScreen::start_hits(const rules::PlayedCard& played, const Audio::Cue& sound) {
    WaitingHits waiting{.hits = played.hits, .last_sound = sound};
    if (played.card.kind == rules::CardKind::attack && !waiting.hits.empty()) {
        // The sound of an attack is the one of its first hit.
        coming_hits_.push_back({.hit = waiting.hits.front(), .sound = sound});
        waiting.hits.erase(waiting.hits.begin());
    }
    if (!waiting.hits.empty()) {
        waiting_hits_.push_back(std::move(waiting));
    }
}

void FightScreen::start_next_hits(float delta_time) {
    for (WaitingHits& waiting : waiting_hits_) {
        waiting.seconds += delta_time;
        if (!can_follow(*audio_, waiting.last_sound, waiting.seconds, quarter_beat)) {
            continue;
        }
        const rules::EnemyHit hit = waiting.hits.front();
        waiting.hits.erase(waiting.hits.begin());
        waiting.last_sound = audio_->play(hit.from_bass ? "bass_hit" : "hit");
        waiting.seconds = 0.0F;
        coming_hits_.push_back({.hit = hit, .sound = waiting.last_sound});
    }
    std::erase_if(waiting_hits_, [](const WaitingHits& waiting) { return waiting.hits.empty(); });
}

void FightScreen::show_heard_hits() {
    std::erase_if(coming_hits_, [this](ComingHit& coming) {
        if (!audio_->is_heard(coming.sound)) {
            return false;
        }
        show_number(hits_on_enemy_, coming.hit.damage, coming.hit.from_bass);
        if (coming.hit.wakes) {
            wake_enemy();
        }
        return true;
    });
    // Until the player hears a hit, the enemy still has what the hit takes.
    enemy_health_ = fight_.state().enemy_health;
    enemy_block_ = shown_.enemy_block;
    const auto add = [this](const rules::EnemyHit& hit) {
        enemy_health_ += hit.damage;
        enemy_block_ += hit.blocked;
    };
    for (const ComingHit& coming : coming_hits_) {
        add(coming.hit);
    }
    for (const WaitingHits& waiting : waiting_hits_) {
        std::ranges::for_each(waiting.hits, add);
    }
}

void FightScreen::wake_enemy() {
    enemy_awake_ = true;
    wake_time_left_ = wake_time;
    // A card after the one that woke the enemy can win before the player hears that
    // hit. Then the music of the end goes on.
    if (fight_.state().outcome == rules::Outcome::open) {
        audio_->wake_fight_music();
    }
}

void FightScreen::show_enemy() {
    next_action_ = shown_.awake && !enemy_awake_ ? sleeping_action_ : shown_.next_action;
    enemy_wakes_ = wake_time_left_ > 0.0F;
    machine_jumps_ = jump_time_left_ > 0.0F;
    enemy_hits_ =
        step_ == Step::enemy_hits || (step_ == Step::enemy_swings && heard_enemy_hits_ > 0);
    arrows_count_ = has_arrows_ && audio_->needs_beat();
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
    const Audio::Press press = audio_->press_on(shown_.lit_beats);
    const rules::EnemyAction next_action = shown_.next_action;
    const std::optional<rules::PlayedCard> played =
        fight_.play(place, press == Audio::Press::on_beat);
    if (!played) {
        return;
    }
    if (played->woke_up) {
        sleeping_action_ = next_action;
    }
    hand_changed_ = true;
    shown_ = fight_.state();
    start_hits(*played, audio_->play(sound_of(played->card.kind)));
    if (played->card.health > 0 && shown_.outcome == rules::Outcome::open) {
        show_number(new_health_, played->health);
    }
    verdict_ = verdict_on(*played, press);
    verdict_time_left_ = verdict_time;
    overdrive_shows_ = played->overdrive;
    if (played->overdrive) {
        audio_->play("overdrive");
        overdrive_time_left_ = overdrive_time;
    } else if (!played->on_beat && !shown_.lamps_safe) {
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

void FightScreen::run_enemy_hits(float delta_time) {
    const bool blocks = enemy_turn_.hits.empty();
    const std::size_t count = blocks ? 1 : enemy_turn_.hits.size();
    enemy_sound_age_ += delta_time;
    if (enemy_sounds_.empty() ||
        (enemy_sounds_.size() < count &&
         can_follow(*audio_, enemy_sounds_.back(), enemy_sound_age_, whole_beat))) {
        enemy_sounds_.push_back(audio_->play(blocks ? "block" : "enemy_hit"));
        enemy_sound_age_ = 0.0F;
    }
    while (heard_enemy_hits_ < enemy_sounds_.size() &&
           audio_->is_heard(enemy_sounds_[heard_enemy_hits_])) {
        show_enemy_hit(heard_enemy_hits_);
        ++heard_enemy_hits_;
    }
    if (heard_enemy_hits_ == count) {
        shown_.block = 0;
        shown_.enemy_block = fight_.state().enemy_block;
        go_to(Step::enemy_hits, step_time);
    }
}

void FightScreen::show_enemy_hit(std::size_t place) {
    jump_time_left_ = jump_time;
    if (place < enemy_turn_.hits.size()) {
        const rules::PlayerHit& hit = enemy_turn_.hits[place];
        shown_.player_health -= hit.damage;
        shown_.block -= hit.blocked;
        show_number(hits_on_player_, hit.damage);
    }
}

void FightScreen::next_step() {
    switch (step_) {
    case Step::player:
    // These two do not end after a fixed time.
    case Step::enemy_swings:
    case Step::over:
        break;
    case Step::enemy_waits:
        enemy_sounds_.clear();
        heard_enemy_hits_ = 0;
        go_to(Step::enemy_swings);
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
