// What all screens of the game have in common.
#pragma once

#include "game/settings.hpp"
#include "rakit_ui.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace insert_beat::game {

// A choice of the player that leaves a screen.
enum class Choice : std::uint8_t { none, fight, title, settings, delay_test, quit };

// Uses and saves the settings that the player chose on a screen.
using ChangeSettings = std::function<void(const Settings&)>;

// A value of the UI at `data`. It is for screens and for the items of their lists.
[[nodiscard]] rkui_binding make_binding(rkui_binding_type type, const void* data) noexcept;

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

    void choose(Choice choice) noexcept { choice_ = choice; }

  private:
    // Changes the values of the screen before the UI reads them.
    virtual void advance(float /*delta_time*/) {}
    // The id of the element that gets the focus when no element has it. Empty:
    // the player can choose nothing now.
    [[nodiscard]] virtual std::string focus_target() const = 0;

    void bind(std::string_view name, const rkui_binding& binding);

    rkui_context* ui_;
    rkui_model model_ = 0;
    rkui_document document_ = 0;
    std::vector<std::string> functions_;
    bool complete_;
    Choice choice_ = Choice::none;
};

} // namespace insert_beat::game
