#!/bin/sh
# Build hstest natively and run it on map files:
#   tools/hstest/run.sh [MAP.dat ...]     default: the two test maps
# Decrypted vertex dumps go to analysis/hstest/ (gitignored: game data stays out of git).
# Built for baseline x86-64 like the DLL: with this CPU's FMA a few clips round
# differently, and the counts no longer match the game's log.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
ZIG=${ZIG:-$HOME/.local/opt/zig-x86_64-linux-0.17.1/zig}
BG="$HOME/.local/share/Steam/steamapps/common/Tactics Ogre Reborn/Data/bg"
OUT="$ROOT/analysis/hstest"
mkdir -p "$OUT"
"$ZIG" cc -O2 -mcpu=baseline -g -std=gnu11 -Wall -Wextra -Werror -fsanitize=undefined,address \
  -o "$OUT/hstest" "$ROOT/tools/hstest/hstest.c" "$ROOT/mod/src/hidden_sides.c" -lm
[ $# -gt 0 ] || set -- "$BG/bg000_01_c1_t00.dat" "$BG/bg003_01_c0_t00.dat"
for map in "$@"; do
  name=$(basename "$map" .dat)
  python3 "$ROOT/tools/mapfile/bgmap.py" dump "$map" "$OUT/$name.bin" >/dev/null
  "$OUT/hstest" "$OUT/$name.bin" "$OUT/$name.new.bin"
done
