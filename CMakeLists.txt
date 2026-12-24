cmake_minimum_required(VERSION 3.28)

project(insert_beat
    VERSION 0.1.0
    DESCRIPTION "Insert Beat: a card battle in a 90s arcade"
    LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

option(INSERT_BEAT_BUILD_GAME
    "Build the game (needs SDL3; downloads Rakit UI and Rakit Audio). OFF builds only the rules" ON)
option(INSERT_BEAT_BUILD_TESTS "Build the tests" ON)

# The libraries come before the compile options of the game, so that the
# warnings and the language settings of the game do not apply to them.
if(INSERT_BEAT_BUILD_GAME)
    include(Dependencies)
endif()
include(BuildSettings)

if(INSERT_BEAT_BUILD_TESTS)
    enable_testing()
    add_library(rakit_test_runner STATIC tests/support/rakit_test_main.cpp)
    target_include_directories(rakit_test_runner PUBLIC tests/support)
endif()

add_subdirectory(src/rules)
if(INSERT_BEAT_BUILD_GAME)
    add_subdirectory(src/game)
    add_subdirectory(src/app)
endif()
if(INSERT_BEAT_BUILD_TESTS)
    add_subdirectory(tests)
endif()
