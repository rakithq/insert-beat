#include "game/texts.hpp"
#include "rakit_test.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

using insert_beat::game::Texts;

namespace {

Texts::Log log_to(std::vector<std::string>& problems) {
    return [&problems](std::string_view problem) { problems.emplace_back(problem); };
}

} // namespace

TEST_CASE("a language file has a key and a text in each line") {
    std::vector<std::string> problems;
    const Texts texts("# The title screen\n"
                      "title.play = Play\n"
                      "\n"
                      "  title.quit=Quit the game  \n"
                      "sum = 1 + 1 = 2",
                      log_to(problems));
    CHECK(texts.find("title.play") == "Play");
    CHECK(texts.find("title.quit") == "Quit the game");
    CHECK(texts.find("sum") == "1 + 1 = 2");
    CHECK(problems.empty());
}

// An editor on Windows can change the ends of the lines.
TEST_CASE("a language file can have the line ends of Windows") {
    std::vector<std::string> problems;
    const Texts texts("a = one\r\n\r\nb = two\r\n", log_to(problems));
    CHECK(texts.find("a") == "one");
    CHECK(texts.find("b") == "two");
    CHECK(problems.empty());
}

TEST_CASE("a key that the file does not have gives no text") {
    std::vector<std::string> problems;
    const Texts texts("title.play = Play\n", log_to(problems));
    CHECK(!texts.find("title").has_value());
    CHECK(!texts.find("").has_value());
    CHECK(texts.fill("no.such.key", {}) == "no.such.key");
}

TEST_CASE("a wrong line and a key that comes twice are reported with their line") {
    std::vector<std::string> problems;
    const Texts texts("a = one\nno text here\n = no key\na = two\n", log_to(problems));
    REQUIRE(problems.size() == 3);
    CHECK(problems[0].contains("line 2"));
    CHECK(problems[1].contains("line 3"));
    CHECK(problems[2].contains("line 4"));
    CHECK(texts.find("a") == "one");
}

TEST_CASE("numbers go to the {} marks of a text in their order") {
    std::vector<std::string> problems;
    const Texts texts("one = {} damage\ntwo = {} of {}\nnone = Quit\n", log_to(problems));
    CHECK(texts.fill("one", std::array{6}) == "6 damage");
    CHECK(texts.fill("two", std::array{34, 50}) == "34 of 50");
    // More marks than numbers, and more numbers than marks.
    CHECK(texts.fill("two", std::array{34}) == "34 of {}");
    CHECK(texts.fill("none", std::array{1}) == "Quit");
}

TEST_CASE("a text has one word for 1 and another one for each other number") {
    std::vector<std::string> problems;
    const Texts texts("draw = Draw {} {card|cards}\nhits = {} damage, {} {time|times}\n"
                      "open = {} {card|cards\nfirst = {card|cards}\n",
                      log_to(problems));
    CHECK(texts.fill("draw", std::array{1}) == "Draw 1 card");
    CHECK(texts.fill("draw", std::array{2}) == "Draw 2 cards");
    CHECK(texts.fill("draw", std::array{0}) == "Draw 0 cards");
    // The word follows the number before it.
    CHECK(texts.fill("hits", std::array{1, 3}) == "1 damage, 3 times");
    CHECK(texts.fill("hits", std::array{3, 1}) == "3 damage, 1 time");
    CHECK(texts.fill("open", std::array{1}).contains("{card|cards"));
    CHECK(!texts.fill("first", std::array{1}).empty());
}
