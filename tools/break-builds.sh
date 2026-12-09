#!/bin/sh
# Test builds for ticket 84 (ADR 0009): one DLL per part, with that part's
# pattern broken as a game update would break it, in build/break/.
#
#   tools/break-builds.sh            # all of them
#   tools/break-builds.sh yaw glow   # only these
#
# Each line below: the DLL's name, the text that breaks it (every pattern or
# import name holding it finds nothing: mod/build.sh's TORFC_BREAK), and the
# patterns it must hit, no more and no fewer (checked first, against
# mod/src). Nothing in mod/src changes. With a needed part broken the log says
# `camera mode: off for this session: ...` and the view never turns; with an
# extra broken the view turns without it (docs/mod.md, "Needed and extra").
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

BUILDS='
yaw|48 8D 4D C7|yaw.c:VIEW_BUILD_PATTERN
hidden-sides|4D 63 46 08|hidden_sides_hook.c:GROUP_DRAW_PATTERN
facing|66 C7 87 A4 00|facing.c:BANK_USER_PATTERN
placement|0F 28 05 ?? ?? ?? ?? 4C 8B F2|placement.c:SPRITE_OFFSET_PATTERN
cursor|44 88 48 20 88 50 10|cursor.c:CURSOR_MOVE_PATTERN
keep-view|4C 8B DC 55 57|keep_view.c:CAMERA_UPDATE_PATTERN
kbm|PeekMessageW|import:PeekMessageW
camera-mode|45 8B FE|camera_mode.c:CAMERA_INPUT_PATTERN
pad-poll|C7 41 30 00 00 00 00|dllmain.c:PAD_POLL_PATTERN
fade|48 FF 60 48|fade.c:LIST_DRAW_PATTERN
cursor-hand|F6 83 C8 1C|facing.c:HAND_USER_PATTERN
map-objects|48 83 EC 70 48 8B F1|map_objects.c:QUEUE_PATTERN
ground|48 63 DA 48 8B F9|fade.c:BATTLE_PATTERN ground.c:BATTLE_PATTERN
glow|F6 47 1C 02|glow.c:QUAD_CALL_PATTERN
'

printf '%s' "$BUILDS" | python3 -c '
import glob, re, sys
pats = {}
for f in sorted(glob.glob("mod/src/*.c")):
    s = open(f).read()
    for m in re.finditer(r"static const char (\w+PATTERN)\[\]\s*=\s*((?:\"[^\"]*\"\s*)+);", s):
        pats[f.split("/")[-1] + ":" + m.group(1)] = "".join(re.findall(r"\"([^\"]*)\"", m.group(2)))
    for name in re.findall(r"hook_import_slot\([^,]+, \"[^\"]+\", \"(\w+)\"\)", s):
        pats["import:" + name] = name
pats["import:_initterm_e"] = "_initterm_e"
bad = 0
for line in sys.stdin.read().strip().splitlines():
    name, text, want = line.split("|")
    hit = sorted(k for k, v in pats.items() if text in v)
    if hit != sorted(want.split()):
        print("break-builds: %s: \"%s\" hits %s, not %s" % (name, text, hit, want), file=sys.stderr)
        bad = 1
sys.exit(bad)
'

printf '%s' "$BUILDS" | while IFS='|' read -r name text want; do
    [ -n "$name" ] || continue
    if [ $# -gt 0 ]; then
        case " $* " in *" $name "*) ;; *) continue ;; esac
    fi
    TORFC_BREAK="$text" OUT="build/break/dinput8-$name.dll" mod/build.sh
done
