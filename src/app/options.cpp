#include "app/options.hpp"

#include "game/game.hpp"
#include "game/read_number.hpp"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace insert_beat::app {

namespace {

using game::read_number;

// The names of all cards or of all enemies.
template <class Table> std::string names_of(const Table& table) {
    std::string names;
    for (const auto& row : table) {
        names += names.empty() ? "" : ", ";
        names += row.id;
    }
    return names;
}

// Reads "all", or the names of cards with a comma between them. Gives the text of
// the problem, or an empty text.
std::string read_cards(std::string_view names, Options& options) {
    options.pack.clear();
    if (names == "all") {
        for (const rules::Card& card : rules::cards::all) {
            options.pack.push_back({.card = card, .count = 1});
        }
        options.pack_order = rules::PackOrder::mixed;
        return {};
    }
    options.pack_order = rules::PackOrder::written;
    for (bool more = true; more;) {
        const std::size_t comma = std::min(names.find(','), names.size());
        const std::string_view name = names.substr(0, comma);
        const std::optional<rules::Card> card = rules::cards::find(name);
        if (!card) {
            return std::format("--cards: there is no card \"{}\". The cards are: {}", name,
                               names_of(rules::cards::all));
        }
        options.pack.push_back({.card = *card, .count = 1});
        more = comma < names.size();
        names.remove_prefix(more ? comma + 1 : comma);
    }
    return {};
}

// Reads the name of an enemy. Gives the text of the problem, or an empty text.
std::string read_enemy(std::string_view name, Options& options) {
    const std::optional<rules::Enemy> enemy = rules::enemies::find(name);
    if (!enemy) {
        return std::format("--enemy: there is no enemy \"{}\". The enemies are: {}", name,
                           names_of(rules::enemies::all));
    }
    options.enemy = *enemy;
    return {};
}

struct ScreenName {
    std::string_view id;
    game::FirstScreen screen;
};
constexpr std::array screens{
    ScreenName{.id = "choose_card", .screen = game::FirstScreen::choose_card},
    ScreenName{.id = "prize_counter", .screen = game::FirstScreen::prize_counter},
    ScreenName{.id = "your_cards", .screen = game::FirstScreen::your_cards},
    ScreenName{.id = "continue", .screen = game::FirstScreen::try_again},
    ScreenName{.id = "end", .screen = game::FirstScreen::end},
    ScreenName{.id = "story", .screen = game::FirstScreen::story},
};

// Reads the name of a screen. Gives the text of the problem, or an empty text.
std::string read_screen(std::string_view name, Options& options) {
    for (const ScreenName& row : screens) {
        if (row.id == name) {
            options.first_screen = row.screen;
            return {};
        }
    }
    return std::format("--screen: there is no screen \"{}\". The screens are: {}", name,
                       names_of(screens));
}

// Reads the options whose problem has a text. Nothing: `name` is not one of them.
std::optional<std::string> read_name(std::string_view name, std::string_view value,
                                     Options& options) {
    if (name == "--cards") {
        return read_cards(value, options);
    }
    if (name == "--enemy") {
        return read_enemy(value, options);
    }
    return name == "--screen" ? std::optional(read_screen(value, options)) : std::nullopt;
}

// Puts the value of the option `name` into `options`. Gives false when the name
// or the value is wrong.
bool read_value(std::string_view name, std::string_view value, Options& options) {
    if (name == "--frames") {
        constexpr int most_frames = 100000;
        options.frames = read_number<int>(value).value_or(0);
        return options.frames >= 1 && options.frames <= most_frames;
    }
    if (name == "--screenshot") {
        options.screenshot = value;
        return !value.empty();
    }
    if (name == "--seed") {
        options.seed = read_number<std::uint64_t>(value);
        return options.seed.has_value();
    }
    return false;
}

} // namespace

std::expected<Options, std::string> read_options(std::span<const char* const> arguments) {
    Options options;
    bool starts_with_fight = false;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string_view name = arguments[index];
        if (name == "--fight") {
            starts_with_fight = true;
            continue;
        }
        ++index;
        if (index == arguments.size()) {
            return std::unexpected(std::string());
        }
        if (std::optional<std::string> problem = read_name(name, arguments[index], options)) {
            if (!problem->empty()) {
                return std::unexpected(std::move(*problem));
            }
        } else if (!read_value(name, arguments[index], options)) {
            return std::unexpected(std::string());
        }
    }
    // A picture has no window, so it has no frames to count.
    if (options.frames != 0 && !options.screenshot.empty()) {
        return std::unexpected(std::string());
    }
    if (options.first_screen != game::FirstScreen::title && (starts_with_fight || options.enemy)) {
        return std::unexpected(std::string("--screen shows a screen of a whole game, so it does "
                                           "not work with --fight or --enemy"));
    }
    if (starts_with_fight) {
        options.first_screen = game::FirstScreen::fight;
    }
    return options;
}

bool keeps_settings(const Options& options) noexcept {
    return options.frames == 0 && options.screenshot.empty();
}

bool keeps_best_score(const Options& options) noexcept {
    const bool normal_start = options.first_screen == game::FirstScreen::title ||
                              options.first_screen == game::FirstScreen::fight;
    return keeps_settings(options) && normal_start && options.pack.empty() && !options.enemy;
}

} // namespace insert_beat::app
