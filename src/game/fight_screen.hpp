// The screen of a fight.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"
#include "rules/way.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace insert_beat::game {

// The rules do each step at once. This screen shows it over time: while the
// enemy acts, the screen shows an older state than the rules have.
class FightScreen final : public Screen {
  public:
    // Shows a new fight. `way` gets its result, and it must exist as long as the
    // screen. Null: nothing comes after this fight. Gives null when the screen does
    // not load.
    [[nodiscard]] static std::unique_ptr<Screen> create(rkui_context* ui, Audio& audio,
                                                        const std::string& assets_folder,
                                                        rules::Fight fight, rules::Way* way);

  private:
    FightScreen(rkui_context* ui, Audio& audio, rules::Fight fight, rules::Way* way);

    void advance(float delta_time) override;
    [[nodiscard]] std::string focus_target() const override;

    // The functions that the HTML calls.
    void press_card(std::size_t place);
    void end_turn();
    void put_down() noexcept { chosen_.reset(); }

    // What the screen shows now. The player can play only in `player`, and choose
    // what comes next only in `over`. Each other step takes a short time.
    enum class Step : std::uint8_t {
        player,
        enemy_waits,
        // Until the player hears the last hit of the enemy.
        enemy_swings,
        enemy_hits,
        enemy_takes,
        ends,
        over,
    };

    // `time` is the time of a step that ends after a fixed time.
    void go_to(Step step, float time = 0.0F) noexcept;
    // Goes on when a step is over.
    void next_step();
    // Starts the sound of each hit of the enemy, and shows each hit when the player
    // hears it.
    void run_enemy_hits(float delta_time);
    void show_enemy_hit(std::size_t place);
    // The player heard the hit that woke the enemy up.
    void wake_enemy();
    void show_enemy();
    void show_new_turn();
    void end_the_fight(float time);
    [[nodiscard]] bool can_pay(const rules::Card& card) const noexcept;
    // The place of the card that the player can pay and that is the nearest to the
    // last press.
    [[nodiscard]] std::optional<std::size_t> nearest_card() const;

    // A number that shows for a short time where somebody was hit or got health.
    struct Number {
        int amount = 0;
        bool from_bass = false;
        float time_left = 0.0F;
    };
    // Shows the number in the place that has been empty for the longest time. When
    // all are in use, the one that is the nearest to its end makes room.
    static void show_number(std::vector<Number>& numbers, int amount, bool from_bass = false);

    // The rules know all hits of a card at once, but the player sees each one when
    // its sound comes. The sounds come one after another, each on the next quarter
    // of a beat.
    struct ComingHit {
        rules::EnemyHit hit;
        Audio::Cue sound;
    };
    struct WaitingHits {
        std::vector<rules::EnemyHit> hits;
        // The sound of the card or of the hit before these, and its age.
        Audio::Cue last_sound;
        float seconds = 0.0F;
    };
    void start_hits(const rules::PlayedCard& played, const Audio::Cue& sound);
    void start_next_hits(float delta_time);
    // Shows the number of each hit that the player hears now.
    void show_heard_hits();
    [[nodiscard]] bool hits_come() const noexcept {
        return !coming_hits_.empty() || !waiting_hits_.empty();
    }

    [[nodiscard]] static rkui_list make_number_list(std::vector<Number>& numbers);
    // Shows what the player has until the end of the fight or of the turn.
    void show_effects();
    [[nodiscard]] rkui_list make_effect_list();
    void show_beat();
    [[nodiscard]] rkui_list make_mark_list();
    [[nodiscard]] rkui_list make_arrow_list();
    void bind_values();
    void bind_lists();
    void add_functions();

    Audio* audio_;
    rules::Fight fight_;
    rules::Way* way_;
    rules::FightState shown_;
    std::optional<std::size_t> chosen_;
    // The card that is on its way to the claw.
    std::optional<std::size_t> taken_;
    // The place of the last press. The focus goes near it when its card is gone.
    std::size_t last_place_ = 0;
    // The player pressed a card away, and the UI still has the hand from before it.
    bool hand_changed_ = false;
    rules::EnemyTurn enemy_turn_;
    // The sounds of the hits in this turn, and the age of the last one. An action
    // with no hit has one sound too.
    std::vector<Audio::Cue> enemy_sounds_;
    float enemy_sound_age_ = 0.0F;
    std::size_t heard_enemy_hits_ = 0;
    // As long as this time runs, the machine jumps at the player.
    float jump_time_left_ = 0.0F;
    // As long as this time runs, a sign tells that the enemy woke up.
    float wake_time_left_ = 0.0F;
    // What the enemy planned before it woke up. It shows until the player hears the
    // hit that woke it.
    rules::EnemyAction sleeping_action_;
    // As long as this time runs, an overdrive keeps all layers of the music.
    float overdrive_time_left_ = 0.0F;
    Step step_ = Step::player;
    float step_time_left_ = 0.0F;
    std::vector<ComingHit> coming_hits_;
    std::vector<WaitingHits> waiting_hits_;
    // A number shows for less than this number of quarters of a beat.
    static constexpr std::size_t most_hits = 8;
    std::vector<Number> hits_on_enemy_ = std::vector<Number>(most_hits);
    std::vector<Number> hits_on_player_ = std::vector<Number>(2);
    std::vector<Number> new_health_ = std::vector<Number>(2);

    // A small sign next to the player. The name is the one of its card.
    struct Effect {
        const rules::Card* card = nullptr;
        int amount = 0;
    };
    std::vector<Effect> effects_;

    // Tells the player for a short time if the last card was on the beat. It is
    // the end of a name in the language file.
    const char* verdict_ = "missed";
    float verdict_time_left_ = 0.0F;
    // The last card was an overdrive.
    bool overdrive_shows_ = false;
    // Nothing when no music plays.
    std::optional<Audio::Beat> beat_;

    // Values for the HTML that come from the others.
    std::int32_t lamps_ = 0;
    bool verdict_shows_ = false;
    bool beat_rests_ = true;
    float ring_glow_ = 0.0F;
    float ring_size_ = 1.0F;
    std::int32_t enemy_health_ = 0;
    std::int32_t most_enemy_health_;
    std::int32_t enemy_block_ = 0;
    rules::EnemyAction next_action_;
    bool enemy_awake_ = false;
    bool enemy_wakes_ = false;
    bool machine_jumps_ = false;
    // Each beat has an arrow, and only the lit ones count.
    bool has_arrows_;
    bool arrows_count_ = false;
    // The energy that has no light.
    std::int32_t more_energy_ = 0;
    float player_percent_ = 0.0F;
    float enemy_percent_ = 0.0F;
    std::int32_t cards_ = 0;
    // Where the focus goes from End turn with the up key. It is a value of the CSS
    // property -rk-nav-up, and the characters after it are zero.
    static constexpr std::size_t most_characters = 16;
    std::array<char, most_characters> above_end_turn_{"auto"};
    bool players_turn_ = true;
    bool enemy_hits_ = false;
    bool enemy_takes_ = false;
    bool over_ = false;
    bool won_ = false;
    // The fight is a part of the way, so another screen comes after each result.
    bool goes_on_;
    // The player won, and gets something for the next fight.
    bool gets_reward_ = false;
    rules::Reward reward_;
};

} // namespace insert_beat::game
