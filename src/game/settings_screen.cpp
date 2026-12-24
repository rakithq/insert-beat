#include "game/settings_screen.hpp"

#include "game/screen.hpp"
#include "game/settings.hpp"
#include "rakit_ui.h"

#include <memory>
#include <string>
#include <utility>

namespace insert_beat::game {

std::unique_ptr<Screen> SettingsScreen::create(rkui_context* ui, const std::string& assets_folder,
                                               const Settings& settings, ChangeSettings change) {
    std::unique_ptr<SettingsScreen> screen(new SettingsScreen(ui, settings, std::move(change)));
    return screen->load(assets_folder + "ui/settings.html") ? std::move(screen) : nullptr;
}

SettingsScreen::SettingsScreen(rkui_context* ui, const Settings& settings, ChangeSettings change)
    : Screen(ui, "settings"), settings_(settings), change_(std::move(change)) {
    show();
    bind("correction", &correction_);
    bind("normal", &normal_);
    bind("wide", &wide_);
    bind("always", &always_);
    add_function(
        "start_test",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<SettingsScreen*>(screen)->choose(Choice::delay_test);
        },
        this);
    add_function(
        "choose_normal",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<SettingsScreen*>(screen)->choose_level(BeatLevel::normal);
        },
        this);
    add_function(
        "choose_wide",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<SettingsScreen*>(screen)->choose_level(BeatLevel::wide);
        },
        this);
    add_function(
        "choose_always",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<SettingsScreen*>(screen)->choose_level(BeatLevel::always);
        },
        this);
    add_function(
        "back",
        [](void* screen, const rkui_call* /*call*/) {
            static_cast<SettingsScreen*>(screen)->choose(Choice::title);
        },
        this);
}

std::string SettingsScreen::focus_target() const {
    // The active level: one press of Enter on the new screen changes nothing.
    if (always_) {
        return "level-always";
    }
    return wide_ ? "level-wide" : "level-normal";
}

void SettingsScreen::choose_level(BeatLevel level) {
    settings_.beat_level = level;
    change_(settings_);
    show();
}

void SettingsScreen::show() noexcept {
    correction_ = settings_.delay_correction;
    normal_ = settings_.beat_level == BeatLevel::normal;
    wide_ = settings_.beat_level == BeatLevel::wide;
    always_ = settings_.beat_level == BeatLevel::always;
}

} // namespace insert_beat::game
