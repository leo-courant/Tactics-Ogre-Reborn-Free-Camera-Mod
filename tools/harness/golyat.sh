#!/bin/sh
# golyat.sh: from the game's start (intro movie or title), New Game through
# every scene to Denam's first turn on Golyat (bg000_01_c1_t00). Writes no
# save: it never loads one, and New Game reaches the battle without saving
# (2026-12-08: every save byte-identical after). Start the game first with
# `flatpak-spawn --host tools/harness/tor.sh start`.
#
# It presses keys, not the pad: some sessions the game takes no input from the
# harness's pad (docs/testing.md), and the keyboard always works.
#
# The only risky press is Return on the title menu (with Load Game highlighted
# it opens the load list, and a second one would load). So Return is pressed
# there only once screen.py has seen New Game highlighted twice running;
# BackSpace, which can't load anything, skips the intro movie. Scenes are
# skipped with Escape then Return; once the battle's turn panel shows, only
# Return, so Escape never opens the battle menu.
set -u
cd "$(dirname "$0")/../.."
H=tools/harness
PY=tools/editor/python.sh
look() { $H/pad "wait ${1:-0}" --shot golyat-now >/dev/null && $PY $H/screen.py analysis/harness/golyat-now.png; }
# key KEY [SECONDS]: hold it 0.15 s (the game misses a shorter press), then wait
key() { flatpak-spawn --host $H/tor.sh xdo keydown "$1" sleep 0.15 keyup "$1" sleep "${2:-0.8}"; }

i=0 new=0
while :; do
    s=$(look 500); echo "golyat.sh: title phase: $s" >&2
    i=$((i + 1))
    [ $i -gt 40 ] && { echo "golyat.sh: no title menu with New Game highlighted; see analysis/harness/golyat-now.png" >&2; exit 1; }
    if [ "$s" = title-newgame ]; then
        new=$((new + 1))
        [ $new -ge 2 ] && break
        continue
    fi
    new=0
    case $s in
        title-load) key w ;;
        title) key w ;;
        battle|turn1) echo "golyat.sh: unexpected screen ($s); see analysis/harness/golyat-now.png" >&2; exit 1 ;;
        *) key BackSpace 3 ;;
    esac
done
key Return 6

# Scenes and questions, then the battle's own talk, until Denam's turn.
i=0
while :; do
    s=$(look)
    [ "$s" = turn1 ] && break
    i=$((i + 1))
    case $s in title*) echo "golyat.sh: back on the title; see analysis/harness/golyat-now.png" >&2; exit 1 ;; esac
    [ $i -gt 120 ] && { echo "golyat.sh: Denam's turn not reached; see analysis/harness/golyat-now.png" >&2; exit 1; }
    case $s in
        battle) key Return 1.8 ;;
        # Left open, the popup pauses the scene ("You cannot skip now", as over
        # "Chapter I"): close it and let the scene run on a while.
        skip) key BackSpace 8 ;;
        *) key Escape 1.5; key Return 2 ;;
    esac
done
echo "golyat.sh: Denam's first turn on Golyat ($i steps)"
