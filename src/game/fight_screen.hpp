// The fight against the claw machine.
#pragma once

#include "game/audio.hpp"
#include "game/screen.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/fight.hpp"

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
    // Starts a new fight. Gives null when the screen does not load.
    [[nodiscard]] static std::unique_ptr<Screen>
    create(rkui_context* ui, Audio& audio, const std::string& assets_folder, std::uint64_t seed);

  private:
    FightScreen(rkui_context* ui, Audio& audio, std::uint64_t seed);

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
        // Until the player hears the hit of the enemy.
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
    void show_new_turn();
    void end_the_fight(float time);
    [[nodiscard]] bool can_pay(const rules::Card& card) const noexcept;
    // The place of the card that the player can pay and that is the nearest to the
    // last press.
    [[nodiscard]] std::optional<std::size_t> nearest_card() const;

    // A number that shows for a short time where somebody was hit.
    struct Hit {
        int damage = 0;
        float time_left = 0.0F;
    };

    // The rules know the damage at once, but the player sees it when the sound
    // of the hit comes.
    struct ComingHit {
        Audio::Cue sound;
        int damage = 0;
    };
    // Shows the number of each hit that the player hears now.
    void show_heard_hits();

    [[nodiscard]] static rkui_list make_hit_list(std::vector<Hit>& hits);
    void show_beat();
    [[nodiscard]] rkui_list make_mark_list();
    void bind_values();
    void bind_lists();
    void add_functions();

    Audio* audio_;
    rules::Fight fight_;
    rules::FightState shown_;
    std::optional<std::size_t> chosen_;
    // The card that is on its way to the claw.
    std::optional<std::size_t> taken_;
    // The place of the last press. The focus goes near it when its card is gone.
    std::size_t last_place_ = 0;
    // The player pressed a card away, and the UI still has the hand from before it.
    bool hand_changed_ = false;
    rules::EnemyTurn enemy_turn_;
    Audio::Cue enemy_sound_;
    // As long as this time runs, an overdrive keeps all layers of the music.
    float overdrive_time_left_ = 0.0F;
    Step step_ = Step::player;
    float step_time_left_ = 0.0F;
    std::vector<ComingHit> coming_hits_;
    // A turn has energy for 3 attacks, so 3 numbers can show at one time.
    std::vector<Hit> hits_on_enemy_ = std::vector<Hit>(3);
    std::vector<Hit> hits_on_player_ = std::vector<Hit>(1);

    // Tells the player for a short time if the last card was on the beat. It is
    // the end of a name in the language file.
    const char* verdict_ = "missed";
    float verdict_time_left_ = 0.0F;
    // The last card was an overdrive.
    bool overdrive_shows_ = false;
    // Nothing when no music plays.
    std::optional<float> beat_;

    // Values for the HTML that come from the others.
    std::int32_t lamps_ = 0;
    bool verdict_shows_ = false;
    bool beat_rests_ = true;
    float ring_glow_ = 0.0F;
    float ring_size_ = 1.0F;
    std::int32_t enemy_health_ = 0;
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
};

} // namespace insert_beat::game
