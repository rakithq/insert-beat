#include "game/settings.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "test_game.hpp"

#include <string>
#include <string_view>

using insert_beat::game::BeatLevel;
using insert_beat::game::Settings;
using insert_beat::test::TestGame;

namespace {

void open_settings(const TestGame& game) {
    REQUIRE(game.game != nullptr);
    REQUIRE(game.update());
    game.click("settings");
    REQUIRE(game.update());
    REQUIRE(game.shows("start-test"));
}

} // namespace

TEST_CASE("the settings show the saved values") {
    TestGame game({.settings = {{.delay_correction = -40, .beat_level = BeatLevel::wide}}});
    open_settings(game);
    CHECK(game.text_of("correction") == "-40 ms");
    CHECK(game.count(".choice.on") == 1);
    CHECK(game.first(".choice.on") == "level-wide");
    CHECK(game.saved.empty());
    CHECK(game.problems.empty());
}

TEST_CASE("one press of Enter on the new settings screen does not change the level") {
    struct Row {
        BeatLevel level;
        std::string_view id;
    };
    for (const Row& row : {
             Row{.level = BeatLevel::normal, .id = "level-normal"},
             Row{.level = BeatLevel::wide, .id = "level-wide"},
             Row{.level = BeatLevel::always, .id = "level-always"},
         }) {
        TestGame game({.settings = {{.beat_level = row.level}}});
        open_settings(game);
        CHECK(game.focus() == row.id);
    }
}

TEST_CASE("a new beat level is saved at once and keeps the sound delay") {
    TestGame game({.settings = {{.delay_correction = 120}}});
    open_settings(game);
    struct Row {
        std::string_view id;
        BeatLevel level;
    };
    for (const Row& row : {
             Row{.id = "level-always", .level = BeatLevel::always},
             Row{.id = "level-wide", .level = BeatLevel::wide},
             Row{.id = "level-normal", .level = BeatLevel::normal},
         }) {
        game.click(row.id);
        REQUIRE(game.update());
        CHECK(game.count(".choice.on") == 1);
        CHECK(game.first(".choice.on") == row.id);
        REQUIRE(!game.saved.empty());
        CHECK((game.saved.back() == Settings{.delay_correction = 120, .beat_level = row.level}));
    }
    CHECK(game.saved.size() == 3);
}

TEST_CASE("the game uses the new beat level in the next fight") {
    TestGame game({.seed = 7});
    open_settings(game);
    game.click("level-always");
    REQUIRE(game.update());
    game.click("back");
    REQUIRE(game.update());
    game.click("play");
    REQUIRE(game.update());
    game.click("go-on");
    REQUIRE(game.update());
    game.click("card-0");
    REQUIRE(game.update());
    game.click("card-0");
    REQUIRE(game.update());
    CHECK(game.text_of("verdict") == "On the beat!");
}

TEST_CASE("Back and Escape go from the settings to the title screen") {
    for (const bool with_escape : {false, true}) {
        TestGame game;
        open_settings(game);
        if (with_escape) {
            CHECK(rkui_back(game.game->ui(), nullptr) == RKUI_OK);
        } else {
            game.click("back");
        }
        REQUIRE(game.update());
        CHECK(game.shows("play"));
        CHECK(game.saved.empty());
    }
}

TEST_CASE("a player with no mouse gets to each setting") {
    TestGame game;
    open_settings(game);
    const auto go = [&](rkui_nav_direction direction) {
        CHECK(rkui_navigate(game.game->ui(), direction, nullptr) == RKUI_OK);
        return game.focus();
    };
    CHECK(game.focus() == "level-normal");
    CHECK(go(RKUI_NAV_DOWN) == "start-test");
    CHECK(go(RKUI_NAV_UP).starts_with("level-"));
    game.click("level-normal");
    CHECK(go(RKUI_NAV_RIGHT) == "level-wide");
    CHECK(go(RKUI_NAV_RIGHT) == "level-always");
    CHECK(go(RKUI_NAV_DOWN) == "start-test");
    CHECK(go(RKUI_NAV_DOWN) == "back");
    CHECK(go(RKUI_NAV_UP) == "start-test");
    CHECK(go(RKUI_NAV_UP).starts_with("level-"));
}

namespace {

bool overlap(const rkui_rect& a, const rkui_rect& b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

// Clicks on the button, and checks that no button of the next screen is there.
void check_double_click(const TestGame& game, std::string_view id) {
    REQUIRE(game.shows(id));
    const rkui_rect box = game.box_of(id);
    game.click(id);
    REQUIRE(game.update());
    int buttons = 0;
    for (const std::string_view next : {
             "play",
             "settings",
             "quit",
             "level-normal",
             "level-wide",
             "level-always",
             "start-test",
             "back",
             "press",
             "skip",
         }) {
        if (game.shows(next)) {
            ++buttons;
            CHECK(!overlap(box, game.box_of(next)));
        }
    }
    CHECK(buttons >= 2);
}

} // namespace

TEST_CASE("the second click of a double click hits no button of the next screen") {
    const TestGame game;
    REQUIRE(game.update());
    check_double_click(game, "settings");
    check_double_click(game, "start-test");
    check_double_click(game, "skip");
    check_double_click(game, "back");
}

namespace {

void check_box_in_window(const TestGame& game, std::string_view id, float width, float height) {
    const rkui_element_layout layout = game.layout_of(id);
    const rkui_rect box = layout.border_box;
    CHECK(box.x >= 0.0F);
    CHECK(box.y >= 0.0F);
    CHECK(box.x + box.width <= width);
    CHECK(box.y + box.height <= height);
    // The text is not wider than its button.
    CHECK(layout.scroll_width <= box.width + 0.5F);
}

} // namespace

TEST_CASE("the settings and the test fit in small, wide and high windows") {
    struct Size {
        float width;
        float height;
    };
    for (const Size& size : {
             Size{.width = 640.0F, .height = 360.0F},
             Size{.width = 3440.0F, .height = 1440.0F},
             Size{.width = 640.0F, .height = 1000.0F},
         }) {
        const TestGame game;
        REQUIRE(game.update(size.width, size.height));
        game.click("settings");
        REQUIRE(game.update(size.width, size.height));
        for (const std::string_view id :
             {"level-normal", "level-wide", "level-always", "start-test", "back"}) {
            check_box_in_window(game, id, size.width, size.height);
        }
        game.click("start-test");
        REQUIRE(game.update(size.width, size.height));
        for (const std::string_view id : {"help", "press", "count", "skip"}) {
            check_box_in_window(game, id, size.width, size.height);
        }
    }
}
