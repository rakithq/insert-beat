#include "game/settings.hpp"
#include "rakit_test.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

using insert_beat::game::BeatLevel;
using insert_beat::game::read_settings;
using insert_beat::game::Settings;
using insert_beat::game::write_settings;

namespace {

Settings settings(int delay_correction, BeatLevel beat_level) {
    return {.delay_correction = delay_correction, .beat_level = beat_level};
}

} // namespace

TEST_CASE("settings come back from their text") {
    for (const BeatLevel level : {BeatLevel::normal, BeatLevel::wide, BeatLevel::always}) {
        for (const int correction : {0, 215, -40, 1000, -1000}) {
            const Settings saved = settings(correction, level);
            CHECK(read_settings(write_settings(saved)) == saved);
        }
    }
}

// A file of an older or a newer game must still work.
TEST_CASE("the names in the settings file stay the same") {
    CHECK(read_settings("delay_correction_ms = 215\nbeat_level = wide\n") ==
          settings(215, BeatLevel::wide));
    CHECK(read_settings("delay_correction_ms = 0\nbeat_level = normal\n") ==
          settings(0, BeatLevel::normal));
    CHECK(read_settings("delay_correction_ms = -7\nbeat_level = always\n") ==
          settings(-7, BeatLevel::always));
}

TEST_CASE("settings can have comments, unknown names and the line ends of Windows") {
    CHECK(read_settings("# My settings\r\n\r\nmusic_volume = 0.5\r\n  beat_level =  wide \r\n"
                        "delay_correction_ms=12\r\n") == settings(12, BeatLevel::wide));
}

// The file can lose its end when the computer stops. It must not give a wrong
// number, such as 21 for 215.
TEST_CASE("settings that are cut give the right values or nothing") {
    const Settings saved = settings(215, BeatLevel::always);
    const std::string text = write_settings(saved);
    for (std::size_t size = 0; size < text.size(); ++size) {
        const std::optional<Settings> read = read_settings(std::string_view(text).substr(0, size));
        CHECK((!read || *read == saved));
    }
    CHECK(!read_settings(std::string_view(text).substr(0, text.size() / 2)));
}

TEST_CASE("a damaged text gives no settings") {
    for (const std::string& text : {
             std::string(""),
             std::string("\n\n"),
             std::string(8, '\0'),
             std::string("\x89PNG\r\n\x1a\n\rIHDR\xff\xfe = \x80"),
             std::string("beat_level = wide\n"),
             std::string("delay_correction_ms = 215\n"),
             std::string("delay_correction_ms = 215\nbeat_level = wid\n"),
             std::string("delay_correction_ms = 215\nbeat_level = WIDE\n"),
             std::string("delay_correction_ms = 215\nbeat_level =\n"),
             std::string("delay_correction_ms = 215\nbeat_level = wide\nthis is no setting\n"),
             std::string("delay_correction_ms = 215\nbeat_level = wide\n= 3\n"),
             std::string(
                 "delay_correction_ms = 215\ndelay_correction_ms = 216\nbeat_level = wide\n"),
             std::string("delay_correction_ms = 215\nbeat_level = wide\nbeat_level = normal\n"),
         }) {
        CHECK(!read_settings(text));
    }
}

TEST_CASE("a wrong number gives no settings") {
    for (const std::string_view number : {
             "",
             "abc",
             "21x",
             "x21",
             "2 1",
             "+21",
             "0x15",
             "1e2",
             "21.5",
             "nan",
             "inf",
             "-inf",
             "-",
             "--5",
             "1001",
             "-1001",
             "99999999999999999999",
             "-99999999999999999999",
         }) {
        CHECK(!read_settings("delay_correction_ms = " + std::string(number) +
                             "\nbeat_level = wide\n"));
    }
}

TEST_CASE("a very large text gives no settings, or its settings, but no crash") {
    CHECK(!read_settings(std::string(std::size_t{1} << 20U, 'x')));
    CHECK(!read_settings(std::string(std::size_t{1} << 16U, '\n')));
    std::string text = write_settings(settings(5, BeatLevel::normal));
    for (int line = 0; line < 10'000; ++line) {
        text += "# a comment\n";
    }
    CHECK(read_settings(text) == settings(5, BeatLevel::normal));
}
