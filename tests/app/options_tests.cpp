#include "app/options.hpp"
#include "rakit_test.hpp"

#include <array>
#include <optional>

using insert_beat::app::Options;
using insert_beat::app::read_options;

TEST_CASE("no arguments start the game until the player quits") {
    const std::optional<Options> options = read_options({});
    REQUIRE(options.has_value());
    CHECK(options->frames == 0);
    CHECK(options->screenshot.empty());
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

TEST_CASE("other arguments are not valid") {
    CHECK(!read_options(std::array{"--help"}));
    CHECK(!read_options(std::array{"--frames"}));
    CHECK(!read_options(std::array{"--screenshot"}));
    CHECK(!read_options(std::array{"--frames", "1", "more"}));
}
