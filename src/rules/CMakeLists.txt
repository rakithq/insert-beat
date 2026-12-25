# The rules of the fight. This library links to nothing, so that tests can play
# whole fights with no window and no sound. scripts/check-rules-includes.sh
# checks its includes.
add_library(insert_beat_rules STATIC fight.cpp random.cpp way.cpp)
target_include_directories(insert_beat_rules PUBLIC "${PROJECT_SOURCE_DIR}/src")
