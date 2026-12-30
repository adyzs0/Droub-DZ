#!/usr/bin/env bash
# Runs every test that does not need Unreal. Usage: Tools/run_tests.sh
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
python3 Tools/gen_data.py
F="-std=c++17 -Wall -Wextra -Wshadow -Werror -Wno-misleading-indentation"
g++ -std=c++17 Tests/test_core.cpp -o "$OUT/core"
g++ $F -O1 -g -fsanitize=address,undefined Tests/test_game.cpp -o "$OUT/game"
g++ $F -O1 -g -fsanitize=address,undefined Tests/test_algiers.cpp -o "$OUT/algiers"
R="$PWD"; cd "$OUT"; ./core; ./game; ./algiers
if [ -d "$R/Tests/ue_stub" ]; then
  # Every Unreal include resolves to the one stand-in header.
  grep -oh '#include "[^"]*"' "$R"/Source/Droub/* | sed 's/#include "\(.*\)"/\1/' | sort -u | while read -r h; do
    if [ ! -f "$R/Source/Droub/$h" ] && [ ! -f "$R/Source/Core/$h" ]; then mkdir -p "$OUT/inc/$(dirname "$h")"; echo '#include "ue.h"' > "$OUT/inc/$h"; fi
  done
  for f in "$R"/Source/Droub/*.cpp; do g++ -std=c++20 -fsyntax-only -Wall -Wshadow -Wno-unused -Wno-uninitialized -Wno-reorder -I"$R/Tests/ue_stub" -I"$OUT/inc" -I"$R/Source/Core" -I"$R/Source/Droub" "$f"; done
  echo "Unreal layer: C++ syntax check against local stubs passed (this is NOT an Unreal build)"
fi
