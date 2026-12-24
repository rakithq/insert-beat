#include "app/options.hpp"
#include "rakit_test.hpp"

#include <array>
#include <optional>

using insert_beat::app::keeps_settings;
using insert_beat::app::Options;
using insert_beat::app::read_options;

TEST_CASE("no arguments start the game until the player quits") {
    const std::optional<Options> options = read_options({});
    REQUIRE(options.has_value());
    CHECK(options->frames == 0);
    CHECK(options->screenshot.empty());
    CHECK(!options->fight);
    CHECK(!options->seed.has_value());
}

TEST_CASE("--frames takes a whole number from 1 to 100000") {
    const std::optional<Options> options = read_options(std::array{"--frames", "100000"});
    REQUIRE(options.has_value());
    CHECK(options->frames == 100000);
    for (const char* const wrong : {"0", "100001", "-1", "+2", " 2", "3.9", "5x", ""}) {
        CHECK(!read_options(std::array{"--frames", wrong}));
    }
}

TEST_CASE("--screenshot takes the name of a file") {
    const std::optional<Options> options = read_options(std::array{"--screenshot", "title.png"});
    REQUIRE(options.has_value());
    CHECK(options->screenshot == "title.png");
    CHECK(!read_options(std::array{"--screenshot", ""}));
}

TEST_CASE("--seed takes a whole number of 64 bits") {
    const std::optional<Options> options =
        read_options(std::array{"--seed", "18446744073709551615"});
    REQUIRE(options.has_value());
    CHECK(options->seed == 18446744073709551615U);
    CHECK(read_options(std::array{"--seed", "0"}).value_or(Options{}).seed == 0U);
    for (const char* const wrong : {"18446744073709551616", "-1", "1.5", "7x", ""}) {
        CHECK(!read_options(std::array{"--seed", wrong}));
    }
}

TEST_CASE("--fight starts with a fight, and options work together in each order") {
    const std::optional<Options> options =
        read_options(std::array{"--fight", "--screenshot", "fight.png", "--seed", "7"});
    REQUIRE(options.has_value());
    CHECK(options->fight);
    CHECK(options->screenshot == "fight.png");
    CHECK(options->seed == 7U);
    CHECK(read_options(std::array{"--seed", "7", "--frames", "5", "--fight"})
              .value_or(Options{})
              .frames == 5);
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
