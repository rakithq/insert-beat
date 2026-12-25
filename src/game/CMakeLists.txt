# The screens and the sounds of the game. It has no window, no GPU and no audio
# device, so that tests can use the real screens.
add_library(insert_beat_game STATIC
    audio.cpp best_score.cpp card_view.cpp choose_card_screen.cpp continue_screen.cpp
    delay_test_screen.cpp end_screen.cpp fight_screen.cpp game.cpp key_lines.cpp
    prize_counter_screen.cpp screen.cpp settings.cpp settings_screen.cpp sound_delay.cpp
    story_screen.cpp texts.cpp title_screen.cpp your_cards_screen.cpp)
target_include_directories(insert_beat_game PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(insert_beat_game
    PUBLIC insert_beat_rules rakit::ui rakit::audio
    PRIVATE rakit::ui_desktop rakit::audio_desktop)
