# Adds a test program that uses the test runner in support/.
#   insert_beat_add_test(<name> SOURCES <files...> LIBRARIES <targets...>)
function(insert_beat_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE rakit_test_runner ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

insert_beat_add_test(insert_beat_rules_tests
    SOURCES rules/fight_tests.cpp rules/random_tests.cpp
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
    insert_beat_add_test(insert_beat_game_tests
        SOURCES game/fight_screen_tests.cpp game/game_tests.cpp game/texts_tests.cpp
        LIBRARIES insert_beat_game)
    insert_beat_add_test(insert_beat_input_tests
        SOURCES app/input_tests.cpp app/options_tests.cpp
        LIBRARIES insert_beat_input insert_beat_game)
    foreach(test IN ITEMS insert_beat_game_tests insert_beat_input_tests)
        target_compile_definitions(${test} PRIVATE
            "INSERT_BEAT_ASSETS=\"${PROJECT_SOURCE_DIR}/assets/\""
            "INSERT_BEAT_TEST_FILES=\"${CMAKE_CURRENT_BINARY_DIR}/files\"")
    endforeach()
    rakit_audio_copy_sdl3_library(insert_beat_input_tests)
endif()
