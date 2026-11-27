#!/bin/sh
# Log every call to a set of code addresses for SECS seconds (ticket 04). Runs on the HOST.
#   tools/memscan/trace.sh PID SECS ADDR...
# Prints "CALL <addr> ret <return address> rcx rdx" per call (gdb dprintf on software
# breakpoints), then gdb detaches and removes them.
set -eu
PID=$1 SECS=$2; shift 2
HERE=$(cd "$(dirname "$0")" && pwd)
CMDS=$(mktemp)
echo "source $HERE/watch.gdb" > "$CMDS"
for a in "$@"; do
  echo "dprintf *$a,\"CALL $a ret %lx rcx %lx rdx %lx\\n\", *(long*)\$rsp, \$rcx, \$rdx" >> "$CMDS"
done
echo "continue" >> "$CMDS"
timeout -s INT "$SECS" gdb -q -nx -p "$PID" -batch -x "$CMDS" 2>&1 | grep '^CALL' || true
rm -f "$CMDS"
kill -CONT "$PID" 2>/dev/null || true
