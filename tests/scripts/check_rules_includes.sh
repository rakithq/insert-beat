#!/bin/sh
# Tests scripts/check-rules-includes.sh with a small copy of the game.
#
#   sh tests/scripts/check_rules_includes.sh SOURCE_DIR
#
# Exit status: 0 if all cases pass, 1 if not.
set -u

if [ $# -ne 1 ]; then
    echo "usage: $0 SOURCE_DIR" >&2
    exit 2
fi
source_dir="$(cd "$1" && pwd)"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT INT TERM
failures=0

# A game whose rules use only the standard library and their own headers. The
# other modules can use everything.
make_game() {
    rm -rf "$work/game"
    mkdir -p "$work/game/scripts" "$work/game/src/rules" "$work/game/src/app"
    cp "$source_dir/scripts/check-rules-includes.sh" "$work/game/scripts/"
    printf '#pragma once\n#include <cstdint>\n' >"$work/game/src/rules/random.hpp"
    printf '#include "rules/random.hpp"\n#include <bit>\n// #include <SDL3/SDL.h>\n' \
        >"$work/game/src/rules/random.cpp"
    printf '#include <SDL3/SDL.h>\n#include "rakit_ui.h"\n' >"$work/game/src/app/main.cpp"
}

# Runs the script. Checks the exit status and that the output has `want`.
expect() {
    name=$1
    want_status=$2
    want=$3
    status=0
    output=$(cd "$work/game" && sh scripts/check-rules-includes.sh 2>&1) || status=$?
    case "$output" in
        *"$want"*) found=1 ;;
        *) found=0 ;;
    esac
    if [ "$status" -ne "$want_status" ] || [ "$found" -eq 0 ]; then
        echo "FAIL $name: exit $status, want $want_status with \"$want\"; output: $output"
        failures=$((failures + 1))
    else
        echo "pass $name"
    fi
}

# Adds the line to a file of the rules: the check must refuse it.
refuse() {
    make_game
    printf '%s\n' "$2" >>"$work/game/src/rules/$3"
    expect "$1" 1 "src/rules/$3:"
}

make_game
expect "rules with only the standard library pass" 0 "the rules use only"

refuse "SDL3 fails" '#include <SDL3/SDL.h>' random.cpp
refuse "the UI fails" '#include "rakit_ui.h"' random.cpp
refuse "the audio fails" '#include <rakit_audio.h>' random.hpp
refuse "another module of the game fails" '#include "game/game.hpp"' random.cpp
refuse "a path out of the rules fails" '#include "rules/../game/game.hpp"' random.cpp
refuse "spaces around the include do not hide it" '  #  include "app/input.hpp"' random.cpp
refuse "a header of the system fails" '#include <windows.h>' random.cpp
refuse "a macro as the name fails" '#include HEADER' random.cpp
refuse "a file with another ending is checked too" '#include <SDL3/SDL.h>' table.inl

make_game
rm -rf "$work/game/src/rules"
expect "a missing folder is an error" 2 "src/rules"

if [ "$failures" -ne 0 ]; then
    echo "$failures case(s) failed"
    exit 1
fi
