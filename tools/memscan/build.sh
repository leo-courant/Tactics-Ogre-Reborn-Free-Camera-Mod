#!/bin/sh
# Build the analysis tool memscan for Linux:  tools/memscan/build.sh  ->  build/memscan
# Same Zig as the mod (docs/mod.md); a static musl binary, so it runs on the host even
# though it is built inside the VS Code Flatpak. Analysis only: nothing here ships.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
ZIG=${ZIG:-$HOME/.local/opt/zig-x86_64-linux-0.17.1/zig}
[ -x "$ZIG" ] || { echo "Zig not found at $ZIG (set ZIG=, or install it as docs/mod.md says)" >&2; exit 1; }
mkdir -p "$ROOT/build"
"$ZIG" cc -target x86_64-linux-musl -O2 -Wall -Wextra -Werror -o "$ROOT/build/memscan" "$ROOT/tools/memscan/memscan.c"
echo "built build/memscan"
