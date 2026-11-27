#!/bin/sh
# Report the code that writes ADDR while the game runs (ticket 04). Runs on the HOST.
#   tools/memscan/watch.sh PID ADDR SECS [SIZE] [HITS]
# Each write that changes the value prints the writing instruction and the stack's
# return addresses inside the exe, then the game continues. After SECS seconds gdb
# detaches and the game runs on untouched. SIZE is 4 (default) or 8 bytes. After HITS
# hits (default 20) gdb detaches early: a stopped game falls behind, and a long stall
# can upset the game's camera.
set -eu
PID=$1 ADDR=$2 SECS=$3 SIZE=${4:-4} HITS=${5:-20}
HERE=$(cd "$(dirname "$0")" && pwd)
T=int; [ "$SIZE" = 8 ] && T=long
CMDS=$(mktemp)
cat > "$CMDS" <<GDB
source $HERE/watch.gdb
set \$n = 0
watch -l *($T*)$ADDR
commands
  silent
  printf "HIT thread %d rip=%lx\n", \$_thread, \$rip
  x/3i \$rip-8
  x/64gx \$rsp
  set \$n = \$n + 1
  if \$n >= $HITS
    delete
    detach
    quit
  end
  continue
end
continue
GDB
timeout -s INT "$SECS" gdb -q -nx -p "$PID" -batch -x "$CMDS" 2>&1 | grep -v '^\[New \|^warning: \|Reading symbols\|^0x[0-9a-f]* in ' || true
rm -f "$CMDS"
# gdb detaches on exit; make sure the game is not left stopped
kill -CONT "$PID" 2>/dev/null || true
