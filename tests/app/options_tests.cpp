#include "app/options.hpp"
#include "rakit_test.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <array>
#include <format>
#include <string>
#include <string_view>

using insert_beat::app::keeps_settings;
using insert_beat::app::Options;
using insert_beat::app::read_options;
using insert_beat::rules::PackOrder;

TEST_CASE("no arguments start the game until the player quits") {
    const auto options = read_options({});
    REQUIRE(options.has_value());
    CHECK(options->frames == 0);
    CHECK(options->screenshot.empty());
    CHECK(!options->fight);
    CHECK(!options->seed.has_value());
}

TEST_CASE("--frames takes a whole number from 1 to 100000") {
    const auto options = read_options(std::array{"--frames", "100000"});
    REQUIRE(options.has_value());
    CHECK(options->frames == 100000);
    for (const char* const wrong : {"0", "100001", "-1", "+2", " 2", "3.9", "5x", ""}) {
        CHECK(!read_options(std::array{"--frames", wrong}));
    }
}

TEST_CASE("--screenshot takes the name of a file") {
    const auto options = read_options(std::array{"--screenshot", "title.png"});
    REQUIRE(options.has_value());
    CHECK(options->screenshot == "title.png");
    CHECK(!read_options(std::array{"--screenshot", ""}));
}

TEST_CASE("--seed takes a whole number of 64 bits") {
    const auto options = read_options(std::array{"--seed", "18446744073709551615"});
    REQUIRE(options.has_value());
    CHECK(options->seed == 18446744073709551615U);
    CHECK(read_options(std::array{"--seed", "0"}).value_or(Options{}).seed == 0U);
    for (const char* const wrong : {"18446744073709551616", "-1", "1.5", "7x", ""}) {
        CHECK(!read_options(std::array{"--seed", wrong}));
    }
}

TEST_CASE("--fight starts with a fight, and options work together in each order") {
    const auto options =
        read_options(std::array{"--fight", "--screenshot", "fight.png", "--seed", "7"});
    REQUIRE(options.has_value());
    CHECK(options->fight);
    CHECK(options->screenshot == "fight.png");
    CHECK(options->seed == 7U);
    CHECK(read_options(std::array{"--seed", "7", "--frames", "5", "--fight"})
              .value_or(Options{})
              .frames == 5);
}

TEST_CASE("--cards takes the names of cards, and the fight starts with them in this order") {
    const auto options = read_options(std::array{"--cards", "laser,remix,remix"});
    REQUIRE(options.has_value());
    CHECK(options->pack_order == PackOrder::written);
    std::string names;
    for (const auto& row : options->pack) {
        CHECK(row.count == 1);
        names += std::string(row.card.id) + " ";
    }
    CHECK(names == "laser remix remix ");
    CHECK(read_options({}).value_or(Options{}).pack.empty());
}

TEST_CASE("--cards all takes one of each card, mixed") {
    const auto options = read_options(std::array{"--cards", "all"});
    REQUIRE(options.has_value());
    CHECK(options->pack_order == PackOrder::mixed);
    CHECK(options->pack.size() == 20);
}

TEST_CASE("--cards with an unknown name tells the name and all names that it knows") {
    const auto options = read_options(std::array{"--cards", "laser,lazer"});
    REQUIRE(!options.has_value());
    CHECK(options.error().contains("\"lazer\""));
    for (const auto& card : insert_beat::rules::cards::all) {
        CHECK(options.error().contains(card.id));
    }
    for (const char* const wrong :
         {"", ",", "laser,", ",laser", "laser remix", "all,laser", "Laser"}) {
        const auto other = read_options(std::array{"--cards", wrong});
        REQUIRE(!other.has_value());
        CHECK(!other.error().empty());
    }
    CHECK(!read_options(std::array{"--cards"}));
}

TEST_CASE("--enemy takes the name of an enemy, and with no name the claw machine fights") {
    CHECK(std::string_view(read_options({}).value_or(Options{}).enemy.id) == "claw_machine");
    for (const auto& enemy : insert_beat::rules::enemies::all) {
        const auto options = read_options(std::array{"--enemy", enemy.id, "--fight"});
        REQUIRE(options.has_value());
        CHECK(std::string_view(options->enemy.id) == enemy.id);
        CHECK(options->fight);
    }
}

TEST_CASE("--enemy with an unknown name tells the name and all names that it knows") {
    for (const char* const wrong : {"dance", "", "claw_machine,dance_machine", "all"}) {
        const auto options = read_options(std::array{"--enemy", wrong});
        REQUIRE(!options.has_value());
        CHECK(options.error() ==
              std::format("--enemy: there is no enemy \"{}\". The enemies are: claw_machine, "
                          "dance_machine, oldest_machine",
                          wrong));
    }
    CHECK(!read_options(std::array{"--enemy"}));
}

TEST_CASE("a picture and a number of frames do not go together") {
    CHECK(!read_options(std::array{"--screenshot", "a.png", "--frames", "5"}));
}

TEST_CASE("only a game that a person plays keeps its settings") {
    Options options;
    CHECK(keeps_settings(options));
    options.fight = true;
    options.seed = 7;
    CHECK(keeps_settings(options));
    options.frames = 5;
    CHECK(!keeps_settings(options));
    options.frames = 0;
    options.screenshot = "a.png";
    CHECK(!keeps_settings(options));
}

TEST_CASE("other arguments are not valid") {
    CHECK(!read_options(std::array{"--help"}));
    CHECK(!read_options(std::array{"--frames"}));
    CHECK(!read_options(std::array{"--screenshot"}));
    CHECK(!read_options(std::array{"--fight", "--seed"}));
    CHECK(!read_options(std::array{"--frames", "1", "more"}));
}
