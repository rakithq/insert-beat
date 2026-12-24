// The real game, with no window and no audio device.
#pragma once

#include "game/game.hpp"
#include "rakit_audio_debug.h"
#include "rakit_test.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace insert_beat::test {

using insert_beat::game::Game;
using insert_beat::game::GameOptions;

struct TestGame {
    std::vector<std::string> problems;
    std::unique_ptr<Game> game;

    explicit TestGame(std::string assets_folder = INSERT_BEAT_ASSETS) {
        GameOptions options;
        options.assets_folder = std::move(assets_folder);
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

    struct Point {
        float x;
        float y;
    };

    // The box of the element with its border, in pixels of the screen.
    [[nodiscard]] rkui_rect box_of(std::string_view id) const {
        rkui_element_layout layout{};
        layout.struct_size = sizeof(layout);
        CHECK(rkui_element_get_layout(game->ui(), find(id), &layout) == RKUI_OK);
        return layout.border_box;
    }

    [[nodiscard]] Point middle_of(std::string_view id) const {
        const rkui_rect box = box_of(id);
        return {.x = box.x + (box.width / 2.0F), .y = box.y + (box.height / 2.0F)};
    }

    [[nodiscard]] std::string text_of(std::string_view id) const {
        std::array<char, 128> text{};
        std::size_t length = 0;
        CHECK(rkui_element_get_text(game->ui(), find(id), text.data(), text.size(), &length) ==
              RKUI_OK);
        return {text.data(), length};
    }

    [[nodiscard]] std::string background_of(std::string_view id) const {
        constexpr std::string_view property = "background-color";
        std::array<char, 64> value{};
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
        std::array<char, 32> id{};
        std::size_t length = 0;
        std::uint32_t found = 0;
        CHECK(rkui_get_focus(game->ui(), &element) == RKUI_OK);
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

    void click(std::string_view id) const {
        point_at(id);
        button(true);
        button(false);
    }
};

} // namespace insert_beat::test
