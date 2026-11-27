#!/bin/sh
# Stop at a code address a few times and print registers and the stack (ticket 04).
# Runs on the HOST.   tools/memscan/brk.sh PID ADDR [HITS] [SECS]
# Prints rip, the argument registers (rcx rdx r8 r9) and the top of the stack, which
# starts with the return address. After HITS hits or SECS seconds gdb detaches.
set -eu
PID=$1 ADDR=$2 HITS=${3:-3} SECS=${4:-10}
HERE=$(cd "$(dirname "$0")" && pwd)
CMDS=$(mktemp)
cat > "$CMDS" <<GDB
source $HERE/watch.gdb
set \$n = 0
hbreak *$ADDR
commands
  silent
  set \$n = \$n + 1
  printf "HIT %d thread %d rip=%lx rcx=%lx rdx=%lx r8=%lx r9=%lx\n", \$n, \$_thread, \$rip, \$rcx, \$rdx, \$r8, \$r9
  printf "  rax=%lx rbx=%lx rsi=%lx rdi=%lx rbp=%lx r12=%lx r13=%lx r14=%lx r15=%lx\n", \$rax, \$rbx, \$rsi, \$rdi, \$rbp, \$r12, \$r13, \$r14, \$r15
  x/24gx \$rsp
  ${EXTRA:-}
  if \$n >= $HITS
    detach
    quit
  end
  continue
end
continue
GDB
timeout -s INT "$SECS" gdb -q -nx -p "$PID" -batch -x "$CMDS" 2>&1 | grep -v '^\[New \|^warning: \|Reading symbols\|^0x[0-9a-f]* in \|debuginfod\|Debuginfod\|<ima\|<https\|Enable debuginfod\|To make this\|libthread_db\|Switching to' || true
rm -f "$CMDS"
kill -CONT "$PID" 2>/dev/null || true
