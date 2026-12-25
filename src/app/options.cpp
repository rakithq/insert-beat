#include "app/options.hpp"

#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace insert_beat::app {

namespace {

// Reads a whole number that is the full text.
template <class Number> std::optional<Number> read_number(std::string_view text) {
    Number number{};
    const char* const begin = std::to_address(text.begin());
    const char* const end = begin + text.size();
    const std::from_chars_result result = std::from_chars(begin, end, number);
    return result.ec == std::errc{} && result.ptr == end ? std::optional(number) : std::nullopt;
}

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
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string_view name = arguments[index];
        if (name == "--fight") {
            options.fight = true;
            continue;
        }
        ++index;
        if (index == arguments.size()) {
            return std::unexpected(std::string());
        }
        if (name == "--cards" || name == "--enemy") {
            std::string problem = name == "--cards" ? read_cards(arguments[index], options)
                                                    : read_enemy(arguments[index], options);
            if (!problem.empty()) {
                return std::unexpected(std::move(problem));
            }
        } else if (!read_value(name, arguments[index], options)) {
            return std::unexpected(std::string());
        }
    }
    // A picture has no window, so it has no frames to count.
    if (options.frames != 0 && !options.screenshot.empty()) {
        return std::unexpected(std::string());
    }
    return options;
}

bool keeps_settings(const Options& options) noexcept {
    return options.frames == 0 && options.screenshot.empty();
}

} // namespace insert_beat::app
