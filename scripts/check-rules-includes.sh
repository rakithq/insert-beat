#!/bin/sh
# Checks that the rules of the fight know nothing about the rest of the game:
# no SDL3, no UI, no audio and no other module. So a test can play whole fights
# with no window and no sound.
#
#   scripts/check-rules-includes.sh
#
# Run it in the root folder of the repository. A file in src/rules/ can include
# only the headers of the C++ standard library (<name>, with no dot and no
# folder) and the headers of the rules ("rules/name.hpp"). For each other
# include, the script prints one line: FILE:LINE:the include.
#
# Exit status: 0 when all includes are allowed, 1 when one is not, 2 when there
# is no src/rules/ folder.
set -eu

if [ ! -d src/rules ]; then
    echo "check-rules-includes: no folder src/rules" >&2
    exit 2
fi

include='^[[:space:]]*#[[:space:]]*include'
allowed="$include"'[[:space:]]*(<[a-z0-9_]+>|"rules/[a-z0-9_]+\.hpp")'
wrong=$(find src/rules -type f -exec grep -nHE "$include" {} + |
    grep -vE "^[^:]*:[0-9]+:${allowed#^}" || true)
if [ -n "$wrong" ]; then
    echo "$wrong"
    echo "check-rules-includes: the rules must not use these headers" >&2
    exit 1
fi
echo "check-rules-includes: the rules use only the standard library"
