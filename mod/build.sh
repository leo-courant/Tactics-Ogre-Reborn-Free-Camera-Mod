#!/bin/sh
# Build the mod DLL:  mod/build.sh   ->  build/dinput8.dll
#
# Test builds (ticket 84, tools/break-builds.sh): TORFC_BREAK=TEXT makes every
# pattern or import name holding TEXT find nothing, and OUT=path names the DLL.
#
# Cross-compiles for 64-bit Windows with Zig's bundled clang and MinGW-w64
# headers/libs. Needs Zig 0.17.1 at $ZIG (default below); see docs/mod.md.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ZIG=${ZIG:-$HOME/.local/opt/zig-x86_64-linux-0.17.1/zig}
[ -x "$ZIG" ] || { echo "Zig not found at $ZIG (set ZIG=, or install it as docs/mod.md says)" >&2; exit 1; }
mkdir -p "$ROOT/build"
cd "$ROOT"
VERSION=$(cat mod/VERSION)
OUT=${OUT:-build/dinput8.dll}
set --
[ -n "${TORFC_BREAK:-}" ] && set -- "-DTORFC_BREAK=\"$TORFC_BREAK\""
mkdir -p "$(dirname "$OUT")"
"$ZIG" cc -target x86_64-windows-gnu -shared -O2 -s -std=gnu11 -Wall -Wextra -Werror \
  -DMOD_VERSION="\"$VERSION\"" "$@" \
  -o "$OUT" mod/src/*.c mod/src/dinput8.def
rm -f "$(dirname "$OUT")"/*.lib "$(dirname "$OUT")"/*.pdb  # import libs zig leaves behind; nothing links against them
echo "built $OUT ($VERSION)${TORFC_BREAK:+, test build: patterns holding \"$TORFC_BREAK\" find nothing}"
