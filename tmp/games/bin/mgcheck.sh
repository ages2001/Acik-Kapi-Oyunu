#!/bin/bash
# a second opinion on src/dx from gcc
cd /home/claude/wt/games
for f in ${@:-src/dx/*.c}; do i686-w64-mingw32-gcc -c -O2 -std=gnu89 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter -Wno-cast-function-type -Wno-unused-function -Wno-misleading-indentation -Iinclude -Isrc/common -Isrc/dx $f -o /tmp/games/t/mg.o 2>&1 | grep -A3 "warning\|error" | grep -v "misleading\|note:\|^--" | head -${MAXW:-40}; done
