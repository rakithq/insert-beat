# Adds a test program that uses the test runner in support/. With PARTS, CTest
# runs its test cases in that number of parts at the same time.
#   insert_beat_add_test(<name> [PARTS <number>]
#       SOURCES <files...> LIBRARIES <targets...>)
function(insert_beat_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "PARTS" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE rakit_test_runner ${arg_LIBRARIES})
    if(NOT arg_PARTS)
        add_test(NAME ${name} COMMAND ${name})
        return()
    endif()
    foreach(part RANGE 1 ${arg_PARTS})
        add_test(NAME ${name}_${part} COMMAND ${name} --shard ${part}/${arg_PARTS})
    endforeach()
endfunction()

insert_beat_add_test(insert_beat_rules_tests
    PARTS 2
    SOURCES rules/balance_tests.cpp rules/card_tests.cpp rules/enemy_tests.cpp
            rules/fight_tests.cpp rules/random_tests.cpp rules/way_tests.cpp
    LIBRARIES insert_beat_rules)

if(UNIX)
    add_test(NAME check_rules_includes
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_rules_includes.sh"
            "${PROJECT_SOURCE_DIR}")
    add_test(NAME check_install_packages
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_install_packages.sh"
            "${PROJECT_SOURCE_DIR}")
endif()

if(INSERT_BEAT_BUILD_GAME)
    # A debug build runs whole fights slowly.
    insert_beat_add_test(insert_beat_game_tests
        PARTS 4
        SOURCES game/beat_tests.cpp game/best_score_tests.cpp game/card_screen_tests.cpp
                game/continue_screen_tests.cpp game/delay_test_screen_tests.cpp
                game/end_screen_tests.cpp game/enemy_screen_tests.cpp game/fight_screen_tests.cpp game/game_tests.cpp
                game/settings_screen_tests.cpp game/settings_tests.cpp
                game/sound_delay_tests.cpp game/texts_tests.cpp game/way_screen_tests.cpp
        LIBRARIES insert_beat_game)
    insert_beat_add_test(insert_beat_input_tests
        SOURCES app/input_tests.cpp app/options_tests.cpp app/player_files_tests.cpp
                app/way_input_tests.cpp
        LIBRARIES insert_beat_input insert_beat_game)
    foreach(test IN ITEMS insert_beat_game_tests insert_beat_input_tests)
        target_compile_definitions(${test} PRIVATE
            "INSERT_BEAT_ASSETS=\"${PROJECT_SOURCE_DIR}/assets/\""
            "INSERT_BEAT_TEST_FILES=\"${CMAKE_CURRENT_BINARY_DIR}/files\"")
    endforeach()
    rakit_audio_copy_sdl3_library(insert_beat_input_tests)
endif()
