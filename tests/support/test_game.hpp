// The real game, with no window and no audio device.
#pragma once

#include "game/game.hpp"
#include "game/settings.hpp"
#include "rakit_audio.h"
#include "rakit_audio_debug.h"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "rules/cards.hpp"
#include "rules/enemies.hpp"
#include "rules/fight.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::test {

using insert_beat::game::FirstScreen;
using insert_beat::game::Game;
using insert_beat::game::GameOptions;
using insert_beat::game::Settings;

struct TestGameOptions {
    std::string assets_folder = INSERT_BEAT_ASSETS;
    std::uint64_t seed = 0;
    bool start_with_fight = false;
    // Another first screen. Nothing: the title screen, or a fight.
    std::optional<FirstScreen> first_screen = std::nullopt;
    // All zero: there is no beat.
    rkau_clock clock{};
    // Nothing: this is the first start.
    std::optional<Settings> settings = Settings{};
    // 0: there is none.
    int best_score = 0;
    // The cards of the player in this order, for example {"laser", "remix"}. Empty:
    // the pack of a new game, mixed.
    // NOLINTNEXTLINE(readability-redundant-member-init): GCC warns without it.
    std::vector<std::string_view> cards{};
    // With no enemy, a game is the way through all three fights.
    const rules::Enemy* enemy = nullptr;
};

struct TestGame {
    std::vector<std::string> problems;
    // The settings of each save, in order.
    std::vector<Settings> saved;
    // The same for the best score.
    std::vector<int> saved_best_scores;
    std::unique_ptr<Game> game;

    explicit TestGame(TestGameOptions test = {}) {
        GameOptions options;
        options.assets_folder = std::move(test.assets_folder);
        options.seed = test.seed;
        options.first_screen = test.first_screen.value_or(
            test.start_with_fight ? FirstScreen::fight : FirstScreen::title);
        options.clock = test.clock;
        options.settings = test.settings;
        options.best_score = test.best_score;
        options.save_best_score = [this](int score) { saved_best_scores.push_back(score); };
        if (!test.cards.empty()) {
            options.pack.clear();
            options.pack_order = rules::PackOrder::written;
        }
        for (const std::string_view name : test.cards) {
            const std::optional<rules::Card> card = rules::cards::find(name);
            REQUIRE(card.has_value());
            options.pack.push_back({.card = *card, .count = 1});
        }
        if (test.enemy != nullptr) {
            options.enemy = *test.enemy;
        }
        options.save_settings = [this](const Settings& settings) { saved.push_back(settings); };
        options.log = [this](std::string_view problem) {
            std::printf("%.*s\n", static_cast<int>(problem.size()), problem.data());
            problems.emplace_back(problem);
        };
        game = Game::create(std::move(options));
    }

    [[nodiscard]] bool update(float width = 1280.0F, float height = 720.0F) const {
        return game->update(width, height, 1.0F / 60.0F);
    }

    // The element with the id `id`, or 0 when the screen does not have it.
    [[nodiscard]] rkui_element find(std::string_view id) const {
        rkui_element element = 0;
        CHECK(rkui_document_find_element_by_id(game->ui(), game->screen(), id.data(), id.size(),
                                               &element) == RKUI_OK);
        return element;
    }

    [[nodiscard]] bool shows(std::string_view id) const { return find(id) != 0; }

    // The number of elements that the CSS selector finds, for example ".card".
    [[nodiscard]] int count(std::string_view selector) const {
        std::size_t found = 0;
        CHECK(rkui_document_query_selector_all(game->ui(), game->screen(), selector.data(),
                                               selector.size(), nullptr, 0, &found) == RKUI_OK);
        return static_cast<int>(found);
    }

    struct Point {
        float x;
        float y;
    };

    [[nodiscard]] rkui_element_layout layout_of(std::string_view id) const {
        rkui_element_layout layout{};
        layout.struct_size = sizeof(layout);
        CHECK(rkui_element_get_layout(game->ui(), find(id), &layout) == RKUI_OK);
        return layout;
    }

    // The box of the element with its border, in pixels of the screen. It does not
    // have the CSS transforms in it.
    [[nodiscard]] rkui_rect box_of(std::string_view id) const { return layout_of(id).border_box; }

    [[nodiscard]] Point middle_of(std::string_view id) const {
        const rkui_rect box = box_of(id);
        return {.x = box.x + (box.width / 2.0F), .y = box.y + (box.height / 2.0F)};
    }

    [[nodiscard]] std::string text_of(std::string_view id) const {
        std::array<char, 512> text{};
        std::size_t length = 0;
        CHECK(rkui_element_get_text(game->ui(), find(id), text.data(), text.size(), &length) ==
              RKUI_OK);
        // The spaces of the HTML file, as the screen shows them.
        std::string shown;
        for (const char character : std::string_view(text.data(), length)) {
            const bool space = character == ' ' || character == '\n';
            if (!space) {
                shown += character;
            } else if (!shown.empty() && shown.back() != ' ') {
                shown += ' ';
            }
        }
        return shown.ends_with(' ') ? shown.substr(0, shown.size() - 1) : shown;
    }

    [[nodiscard]] std::string style_of(std::string_view id, std::string_view property) const {
        std::array<char, 128> value{};
        std::size_t length = 0;
        CHECK(rkui_element_get_computed_style(game->ui(), find(id), property.data(),
                                              property.size(), value.data(), value.size(),
                                              &length) == RKUI_OK);
        return {value.data(), length};
    }

    void point_at(std::string_view id) const {
        const Point point = middle_of(id);
        CHECK(rkui_pointer_move(game->ui(), point.x, point.y, nullptr) == RKUI_OK);
    }

    void button(bool down) const {
        CHECK(rkui_pointer_button(game->ui(), RKUI_POINTER_BUTTON_PRIMARY, down ? 1U : 0U,
                                  nullptr) == RKUI_OK);
    }

    // The id of the element with the focus. Empty: no element has it.
    [[nodiscard]] std::string focus() const {
        rkui_element element = 0;
        CHECK(rkui_get_focus(game->ui(), &element) == RKUI_OK);
        return id_of(element);
    }

    // The id of the first element that the CSS selector finds, or empty.
    [[nodiscard]] std::string first(std::string_view selector) const {
        rkui_element element = 0;
        CHECK(rkui_document_query_selector(game->ui(), game->screen(), selector.data(),
                                           selector.size(), &element) == RKUI_OK);
        return id_of(element);
    }

    [[nodiscard]] std::string id_of(rkui_element element) const {
        std::array<char, 32> id{};
        std::size_t length = 0;
        std::uint32_t found = 0;
        if (element == 0 || rkui_element_get_attribute(game->ui(), element, "id", 2, id.data(),
                                                       id.size(), &length, &found) != RKUI_OK) {
            return {};
        }
        return {id.data(), length};
    }

    // The number of sounds of the event `name` that play.
    [[nodiscard]] int playing(std::string_view name) const {
        std::array<rkau_debug_voice, 8> voices{};
        voices.front().struct_size = sizeof(rkau_debug_voice);
        std::uint32_t count = 0;
        CHECK(rkau_debug_get_voices(game->audio(), voices.data(),
                                    static_cast<std::uint32_t>(voices.size()), &count) == RKAU_OK);
        int found = 0;
        for (const rkau_debug_voice& voice : voices) {
            if (std::string_view(voice.event_name, voice.event_name_length) == name) {
                ++found;
            }
        }
        return found;
    }

    void click(std::string_view id) const { click_at(middle_of(id)); }

    void click_at(Point point) const {
        CHECK(rkui_pointer_move(game->ui(), point.x, point.y, nullptr) == RKUI_OK);
        button(true);
        button(false);
    }
};

// The two boxes have a point in common.
[[nodiscard]] inline bool overlap(const rkui_rect& one, const rkui_rect& other) {
    return one.x < other.x + other.width && other.x < one.x + one.width &&
           one.y < other.y + other.height && other.y < one.y + one.height;
}

// These elements are in the picture, one below the other, and each text is in its box.
inline void check_column(const TestGame& game, std::initializer_list<std::string_view> ids) {
    float top = 0.0F;
    for (const std::string_view id : ids) {
        const rkui_element_layout layout = game.layout_of(id);
        CHECK(layout.has_box == 1);
        CHECK(layout.scroll_width <= layout.border_box.width + 0.5F);
        CHECK(layout.border_box.x >= 0.0F);
        CHECK(layout.border_box.x + layout.border_box.width <= 1280.0F);
        CHECK(layout.border_box.y >= top);
        top = layout.border_box.y + layout.border_box.height;
    }
    CHECK(top <= 720.0F);
}

// All texts of the card in this place are in the card, one below the other.
inline void check_texts_of_card(const TestGame& game, int place) {
    const rkui_rect card = game.box_of(std::format("card-{}", place));
    float top = card.y;
    for (const std::string_view part : {"name", "effect", "bonus"}) {
        const auto text = game.layout_of(std::format("{}-{}", part, place));
        CHECK(text.has_box == 1);
        CHECK(text.scroll_width <= text.border_box.width + 0.5F);
        CHECK(text.border_box.x >= card.x);
        CHECK(text.border_box.x + text.border_box.width <= card.x + card.width);
        CHECK(text.border_box.y >= top);
        top = text.border_box.y + text.border_box.height;
    }
    CHECK(top <= card.y + card.height);
}

// The same for each card of the hand, and no card is over another one.
inline void check_texts_of_hand(const TestGame& game, int count) {
    REQUIRE(game.count(".card") == count);
    const rkui_rect block = game.box_of("block");
    float left = block.x + block.width;
    for (int place = 0; place < count; ++place) {
        const rkui_rect card = game.box_of(std::format("card-{}", place));
        CHECK(card.x >= left);
        left = card.x + card.width;
        check_texts_of_card(game, place);
    }
    CHECK(left <= game.box_of("end-turn").x);
}

} // namespace insert_beat::test
