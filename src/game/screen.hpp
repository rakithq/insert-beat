// What all screens of the game have in common.
#pragma once

#include "game/settings.hpp"
#include "rakit_ui.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::game {

// A choice of the player that leaves a screen.
enum class Choice : std::uint8_t {
    none,
    new_game,
    // To the place on the way where the player is now.
    go_on,
    // To the same place, after the story of it.
    after_story,
    // The cards of the player, to look at them or to take one out.
    your_cards,
    take_out,
    title,
    settings,
    delay_test,
    quit,
};

// Uses and saves the settings that the player chose on a screen.
using ChangeSettings = std::function<void(const Settings&)>;

// A value of the UI at `data`. It is for screens and for the items of their lists.
[[nodiscard]] rkui_binding make_binding(rkui_binding_type type, const void* data) noexcept;

// The only argument of a call from the HTML when it is a place in a list, or nothing.
[[nodiscard]] std::optional<std::size_t> place_in(const rkui_call& call) noexcept;

// A screen is one document of the UI with its data model and its functions. The
// destructor takes all of them out of the UI.
class Screen {
  public:
    virtual ~Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;
    Screen(Screen&&) = delete;
    Screen& operator=(Screen&&) = delete;

    // Runs one frame of the UI. When no element has the focus after it, for
    // example because the played card is gone, the screen gives the focus to a
    // useful element, so that the keyboard and the gamepad always work.
    [[nodiscard]] bool update(float delta_time);

    [[nodiscard]] Choice choice() const noexcept { return choice_; }
    [[nodiscard]] rkui_document document() const noexcept { return document_; }

  protected:
    // `model` is the name in the data-model attribute of the document.
    Screen(rkui_context* ui, std::string_view model);

    // These give the document its values and its functions, before load(). A
    // value must stay at its place as long as the screen exists.
    void bind(std::string_view name, const std::int32_t* value);
    void bind(std::string_view name, const float* value);
    void bind(std::string_view name, const bool* value);
    // The text ends with a zero.
    void bind(std::string_view name, const char* value);
    void bind(std::string_view name, const rkui_list& list);
    void add_function(std::string_view name, rkui_function function, void* user_data);

    // Loads the document. Gives false when this, or a call before it, failed.
    [[nodiscard]] bool load(const std::string& path);

    // Only the first choice counts, because more presses can come in the same frame. A
    // function that also changes the game asks choice() before.
    void choose(Choice choice) noexcept {
        if (choice_ == Choice::none) {
            choice_ = choice;
        }
    }

    // The element with this id gets the focus in this frame, and a panel scrolls until
    // the player sees all of it.
    void move_focus(std::string id) { next_focus_ = std::move(id); }

  private:
    // Changes the values of the screen before the UI reads them.
    virtual void advance(float /*delta_time*/) {}
    // The id of the element that gets the focus when no element has it. Empty:
    // the player can choose nothing now.
    [[nodiscard]] virtual std::string focus_target() const = 0;

    void bind(std::string_view name, const rkui_binding& binding);
    [[nodiscard]] bool set_focus(std::string_view id);

    rkui_context* ui_;
    rkui_model model_ = 0;
    rkui_document document_ = 0;
    std::vector<std::string> functions_;
    // Empty: the focus stays where it is.
    std::string next_focus_;
    bool complete_;
    Choice choice_ = Choice::none;
};

} // namespace insert_beat::game
