#include "game/texts.hpp"
#include "rakit_test.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::game::Texts;

namespace {

struct Problems {
    std::vector<std::string> list;
    Texts::Log log = [this](std::string_view problem) { list.emplace_back(problem); };
};

} // namespace

TEST_CASE("a language file has a key and a text in each line") {
    Problems problems;
    const Texts texts("# The title screen\n"
                      "title.play = Play\n"
                      "\n"
                      "  title.quit=Quit the game  \n"
                      "sum = 1 + 1 = 2",
                      problems.log);
    CHECK(texts.find("title.play") == "Play");
    CHECK(texts.find("title.quit") == "Quit the game");
    CHECK(texts.find("sum") == "1 + 1 = 2");
    CHECK(problems.list.empty());
}

// An editor on Windows can change the ends of the lines.
TEST_CASE("a language file can have the line ends of Windows") {
    Problems problems;
    const Texts texts("a = one\r\n\r\nb = two\r\n", problems.log);
    CHECK(texts.find("a") == "one");
    CHECK(texts.find("b") == "two");
    CHECK(problems.list.empty());
}

TEST_CASE("a key that the file does not have gives no text") {
    Problems problems;
    const Texts texts("title.play = Play\n", problems.log);
    CHECK(!texts.find("title").has_value());
    CHECK(!texts.find("").has_value());
    CHECK(texts.fill("no.such.key", {}) == "no.such.key");
}

TEST_CASE("a wrong line and a key that comes twice are reported with their line") {
    Problems problems;
    const Texts texts("a = one\nno text here\n = no key\na = two\n", problems.log);
    REQUIRE(problems.list.size() == 3);
    CHECK(problems.list[0].contains("line 2"));
    CHECK(problems.list[1].contains("line 3"));
    CHECK(problems.list[2].contains("line 4"));
    CHECK(texts.find("a") == "one");
}

TEST_CASE("numbers go to the {} marks of a text in their order") {
    Problems problems;
    const Texts texts("one = {} damage\ntwo = {} of {}\nnone = Quit\n", problems.log);
    CHECK(texts.fill("one", std::array{6}) == "6 damage");
    CHECK(texts.fill("two", std::array{34, 50}) == "34 of 50");
    // More marks than numbers, and more numbers than marks.
    CHECK(texts.fill("two", std::array{34}) == "34 of {}");
    CHECK(texts.fill("none", std::array{1}) == "Quit");
}
