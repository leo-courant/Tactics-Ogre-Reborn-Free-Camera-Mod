# Attach to the game and report every write to a watched address (ticket 04).
# Used by tools/memscan/watch.sh; $WATCH_ADDR comes in through -ex before this file.
set debuginfod enabled off
set pagination off
set confirm off
set auto-solib-add off
set print thread-events off
handle SIGUSR1 SIGUSR2 SIGSEGV SIGBUS SIGILL SIGPIPE SIGALRM SIGCHLD SIGIO SIGWINCH SIGPROF nostop noprint pass
handle SIG32 SIG33 SIG34 SIG35 SIG36 SIG37 SIG38 SIG39 SIG40 SIG41 SIG42 SIG43 SIG44 SIG64 nostop noprint pass
