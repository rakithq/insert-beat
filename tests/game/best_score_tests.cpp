#include "game/best_score.hpp"
#include "rakit_test.hpp"

#include <cstddef>
#include <string>
#include <string_view>

using insert_beat::game::read_best_score;
using insert_beat::game::write_best_score;

TEST_CASE("the best score comes back from its text") {
    for (const int score : {1, 4550, 123456}) {
        CHECK(read_best_score(write_best_score(score)) == score);
    }
}

// A file of an older or a newer game must still work.
TEST_CASE("the name in the file of the best score stays the same") {
    CHECK(read_best_score("best_score = 4550\n") == 4550);
    CHECK(read_best_score("# Mine\r\nplayer = me\r\n best_score=12 \r\n") == 12);
}

// The file can lose its end when the computer stops. It must not give a wrong number,
// such as 45 for 4550.
TEST_CASE("a best score that is cut gives the right number or nothing") {
    const std::string text = write_best_score(4550);
    for (std::size_t size = 0; size < text.size(); ++size) {
        CHECK(read_best_score(std::string_view(text).substr(0, size)) == 0);
    }
}

TEST_CASE("a damaged text gives no best score") {
    for (const std::string_view text : {
             "",
             "\n",
             "best_score = \n",
             "best_score = -5\n",
             "best_score = 12a\n",
             "best_score = 99999999999999\n",
             "best_score = 12\nbest_score = 13\n",
             "best_score = 12\nno key\n",
         }) {
        CHECK(read_best_score(text) == 0);
    }
}
