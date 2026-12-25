// The story, the end of a won game and the best score.
#include "game/game.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/enemies.hpp"
#include "test_game.hpp"

#include <format>
#include <string_view>
#include <vector>

using insert_beat::game::FirstScreen;
using insert_beat::test::check_column;
using insert_beat::test::overlap;
using insert_beat::test::TestGame;

namespace enemies = insert_beat::rules::enemies;

namespace {

void press(const TestGame& game, std::string_view id) {
    game.click(id);
    REQUIRE(game.update());
}

} // namespace

// The story.

TEST_CASE("a new game starts with the story, and one press or Escape skips it") {
    const TestGame game({.seed = 7});
    REQUIRE(game.update());
    const rkui_rect play = game.box_of("play");
    press(game, "play");
    CHECK(game.text_of("line-3") == "You pick it up, and all the lights go on.");
    CHECK(!overlap(play, game.box_of("go-on")));
    const rkui_rect go_on = game.box_of("go-on");
    press(game, "go-on");
    CHECK(game.text_of("enemy-name") == "Claw machine");
    CHECK(!overlap(go_on, game.box_of("end-turn")));
    CHECK(!overlap(go_on, game.box_of("card-4")));

    const TestGame escape({.first_screen = FirstScreen::story});
    REQUIRE(escape.update());
    CHECK(rkui_back(escape.game->ui(), nullptr) == RKUI_OK);
    REQUIRE(escape.update());
    CHECK(escape.text_of("enemy-name") == "Claw machine");
    CHECK(escape.problems.empty());
}

TEST_CASE("a single fight and a second try have no story") {
    const TestGame single({.enemy = &enemies::dance_machine});
    REQUIRE(single.update());
    press(single, "play");
    CHECK(single.text_of("enemy-name") == "Dance machine");

    const TestGame again({.first_screen = FirstScreen::try_again});
    REQUIRE(again.update());
    press(again, "continue");
    CHECK(again.text_of("enemy-name") == "Dance machine");
}

// The end.

TEST_CASE("the end of a game shows each part of the score, and the parts make the total") {
    const TestGame game({.first_screen = FirstScreen::end});
    REQUIRE(game.update());
    struct Part {
        std::string_view name;
        std::string_view count;
        std::string_view points;
    };
    for (const Part& part : {
             Part{.name = "enemies", .count = "3 × 1000", .points = "3000"},
             Part{.name = "cards_on_beat", .count = "53 × 10", .points = "530"},
             Part{.name = "overdrives", .count = "9 × 100", .points = "900"},
             Part{.name = "health", .count = "31 × 20", .points = "620"},
             Part{.name = "continues", .count = "1 × -500", .points = "-500"},
         }) {
        CHECK(game.text_of(std::format("count-{}", part.name)) == part.count);
        CHECK(game.text_of(std::format("points-{}", part.name)) == part.points);
    }
    CHECK(game.text_of("total") == "4550");
    CHECK(game.focus() == "play-again");
    check_column(game, {
                           "points-enemies",
                           "points-cards_on_beat",
                           "points-overdrives",
                           "points-health",
                           "points-continues",
                           "total",
                           "new-best",
                           "made",
                           "fonts",
                           "sounds",
                           "more",
                           "play-again",
                       });
    CHECK(rkui_back(game.game->ui(), nullptr) == RKUI_OK);
    REQUIRE(game.update());
    CHECK(game.shows("total"));
    CHECK(game.problems.empty());
}

TEST_CASE("Play again starts a new game with its story") {
    const TestGame game({.first_screen = FirstScreen::end});
    REQUIRE(game.update());
    const rkui_rect again = game.box_of("play-again");
    press(game, "play-again");
    CHECK(game.text_of("line-1") == "Two in the morning. You clean the arcade, as always.");
    CHECK(!overlap(again, game.box_of("go-on")));
    press(game, "go-on");
    CHECK(game.text_of("enemy-name") == "Claw machine");
    CHECK(game.text_of("player-health") == "50 / 50");
}

// The best score.

TEST_CASE("the first won game makes the best score, and the title screen shows it") {
    const TestGame game({.first_screen = FirstScreen::end});
    REQUIRE(game.update());
    CHECK(game.text_of("new-best") == "New best score");
    CHECK(!game.shows("best-score"));
    CHECK(game.saved_best_scores == std::vector{4550});
    const rkui_rect leave = game.box_of("to-title");
    press(game, "to-title");
    CHECK(game.text_of("best-score") == "Best score: 4550");
    for (const std::string_view id : {"play", "settings", "quit"}) {
        CHECK(!overlap(leave, game.box_of(id)));
    }
    check_column(game, {"play", "settings", "quit", "best-score"});
}

TEST_CASE("only a higher score is a new best score") {
    struct Case {
        int old;
        std::string_view shown;
        std::vector<int> saved;
    };
    for (const Case& test : {
             Case{.old = 4549, .shown = "", .saved = {4550}},
             Case{.old = 4550, .shown = "Best score: 4550", .saved = {}},
             Case{.old = 6000, .shown = "Best score: 6000", .saved = {}},
         }) {
        const TestGame game({.first_screen = FirstScreen::end, .best_score = test.old});
        REQUIRE(game.update());
        CHECK(game.shows("new-best") == test.shown.empty());
        CHECK(game.shows("best-score") != test.shown.empty());
        if (!test.shown.empty()) {
            CHECK(game.text_of("best-score") == test.shown);
        }
        CHECK(game.saved_best_scores == test.saved);
    }
}

TEST_CASE("the title screen has the best score only when there is one, and its buttons stay") {
    const TestGame none;
    REQUIRE(none.update());
    CHECK(!none.shows("best-score"));
    const TestGame some({.best_score = 3210});
    REQUIRE(some.update());
    CHECK(some.text_of("best-score") == "Best score: 3210");
    CHECK(some.box_of("play").y == none.box_of("play").y);
}
