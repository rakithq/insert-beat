# The program: the window, the input, the GPU and the audio device. The parts
# that a test can use with no window are in their own library.
add_library(insert_beat_input STATIC input.cpp options.cpp settings_file.cpp)
target_include_directories(insert_beat_input PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(insert_beat_input PUBLIC insert_beat_game SDL3::SDL3)

add_executable(insert_beat main.cpp frame.cpp log.cpp screenshot.cpp window.cpp)
target_link_libraries(insert_beat PRIVATE
    insert_beat_input insert_beat_game rakit::ui_sdl3_gpu rakit::audio_sdl3)
# WIN32_EXECUTABLE: Windows opens no console window next to the game.
set_target_properties(insert_beat PROPERTIES
    OUTPUT_NAME insert-beat
    WIN32_EXECUTABLE ON
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/game")
rakit_audio_copy_sdl3_library(insert_beat)

# The game reads its assets from the folder next to the program. This runs in
# each build, so a changed asset needs no change of the code.
add_custom_target(insert_beat_assets ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${PROJECT_SOURCE_DIR}/assets" "${PROJECT_BINARY_DIR}/game/assets"
    COMMENT "Copying the assets"
    VERBATIM)
add_dependencies(insert_beat insert_beat_assets)
