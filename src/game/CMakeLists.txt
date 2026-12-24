# The screens and the sounds of the game. It has no window, no GPU and no audio
# device, so that tests can use the real screens.
add_library(insert_beat_game STATIC
    audio.cpp fight_screen.cpp game.cpp screen.cpp texts.cpp title_screen.cpp)
target_include_directories(insert_beat_game PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(insert_beat_game
    PUBLIC rakit::ui rakit::audio
    PRIVATE insert_beat_rules rakit::ui_desktop rakit::audio_desktop)
