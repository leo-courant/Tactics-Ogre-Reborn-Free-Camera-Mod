#!/bin/sh
# Test harness for Tactics Ogre Reborn (ticket 01). Runs on the HOST: from the
# VS Code Flatpak, call it as  flatpak-spawn --host tools/harness/tor.sh CMD ...
#
#   start        create the virtual gamepad (vpad.py, before the game so Wine sees
#                it at startup), then launch the game in a headless gamescope (it
#                never shows on the desktop), through Proton with Steam running
#   shot OUT.png [WIDTH]  screenshot of the game, optionally scaled down to WIDTH px
#   key KEY...   keyboard input via xdotool (xdotool key names, e.g. Return Escape w)
#   xdo ARGS...  any xdotool command in the game's session (mouse: mousemove X Y, click 2)
#   rec OUT.mp4 [SECS]  record the game's screen for SECS seconds (default 10), 960 px wide,
#                30 fps; TOR_REC_W, _FPS, _CRF and _PRESET change that (docs/testing.md)
#   status       is it running?
#   stop         quit the game and remove the pad: stops both systemd user units,
#                which kills every process they started (gamescope, Proton,
#                wineserver, the game)
#
# Drive the pad with tools/harness/pad (from the sandbox or the host).
#
# Runtime files (logs, session env, screenshots) go to analysis/harness/ (gitignored).
# Extra env for the game (e.g. WINEDLLOVERRIDES for the mod) can be passed with
# TOR_ENV="NAME=value NAME2=value" on start.
# The game is muted: start points its audio at a silent null sink ("tor_mute"),
# made then and removed by stop. TOR_SOUND=1 on start plays it as usual.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUN="$ROOT/analysis/harness"
STEAM="$HOME/.local/share/Steam"
APPS="$STEAM/steamapps"
GAME="$APPS/common/Tactics Ogre Reborn"
PROTON_DIR="$APPS/common/Proton - Experimental"
SLR_DIR="$APPS/common/SteamLinuxRuntime_4"
W=${TOR_W:-1920} H=${TOR_H:-1080}  # TOR_W=1280 TOR_H=800 on start: the Steam Deck's screen (ticket 83)
HZ=${TOR_HZ:-60}  # gamescope's refresh; TOR_HZ=120 on start for release clips (ticket 90, docs/testing.md)
UNIT=tor-harness
PAD_UNIT=tor-vpad
# gamescope must composite on the GPU the game renders on: on Intel (the default)
# it segfaults importing the NVIDIA-rendered frames (anv_AllocateMemory)
GPU=10de:2f58
mkdir -p "$RUN"

session() {  # load DISPLAY and GAMESCOPE_WAYLAND_DISPLAY of the running session
  [ -f "$RUN/session.env" ] || { echo "not running (no session.env)" >&2; exit 1; }
  . "$RUN/session.env"
  export DISPLAY GAMESCOPE_WAYLAND_DISPLAY
}

game_pids() { pgrep -f 'Tactics Ogre Reborn.exe' || true; }

case "${1:-}" in
start)
  if [ -n "$(game_pids)" ]; then echo "already running"; exit 1; fi
  pgrep -x steam >/dev/null || { echo "Steam client is not running" >&2; exit 1; }
  rm -f "$RUN/session.env"
  systemctl --user stop "$PAD_UNIT" 2>/dev/null || true
  systemctl --user reset-failed "$PAD_UNIT" 2>/dev/null || true
  rm -f "$RUN/pad.fifo" "$RUN/pad.fifo.ack"
  MUTE=""
  if [ -z "${TOR_SOUND:-}" ]; then
    pactl list short sinks | grep -q '\btor_mute\b' || \
      pactl load-module module-null-sink sink_name=tor_mute sink_properties=device.description=TOR-muted > "$RUN/mute.module"
    MUTE="export PULSE_SINK=tor_mute"
  fi
  systemd-run --user --unit="$PAD_UNIT" --collect -p TimeoutStopSec=5 \
    sh -c "exec python3 '$ROOT/tools/harness/vpad.py' serve '$RUN/pad.fifo' > '$RUN/vpad.log' 2>&1"
  i=0; while [ ! -p "$RUN/pad.fifo" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i+1)); done
  [ -p "$RUN/pad.fifo" ] || { echo "virtual pad did not start; see $RUN/vpad.log" >&2; exit 1; }
  cat > "$RUN/inner.sh" <<EOF
#!/bin/sh
# written by tor.sh start; runs inside gamescope
echo "DISPLAY=\$DISPLAY" > "$RUN/session.env.tmp"
echo "GAMESCOPE_WAYLAND_DISPLAY=\$GAMESCOPE_WAYLAND_DISPLAY" >> "$RUN/session.env.tmp"
mv "$RUN/session.env.tmp" "$RUN/session.env"
export SteamAppId=1451090 SteamGameId=1451090 STEAM_COMPAT_APP_ID=1451090
export STEAM_COMPAT_DATA_PATH="$APPS/compatdata/1451090"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$STEAM"
export STEAM_COMPAT_INSTALL_PATH="$GAME"
export STEAM_COMPAT_TOOL_PATHS="$PROTON_DIR:$SLR_DIR"
export PROTON_LOG=1 PROTON_LOG_DIR="$RUN"
${TOR_ENV:+export $TOR_ENV}
$MUTE
cd "$GAME"
exec "$SLR_DIR/_v2-entry-point" --verb=waitforexitandrun -- \
  "$PROTON_DIR/proton" waitforexitandrun "$GAME/Tactics Ogre Reborn.exe"
EOF
  chmod +x "$RUN/inner.sh"
  # A transient systemd user unit: survives flatpak-spawn returning (a plain
  # background process is killed with it), and "stop" kills its whole cgroup.
  systemctl --user reset-failed "$UNIT" 2>/dev/null || true
  systemd-run --user --unit="$UNIT" --collect -p KillMode=control-group -p TimeoutStopSec=10 \
    -E PATH="$PATH" -E HOME="$HOME" \
    sh -c "exec gamescope --backend headless --prefer-vk-device $GPU -W $W -H $H -w $W -h $H -r $HZ -- '$RUN/inner.sh' > '$RUN/gamescope.log' 2>&1 < /dev/null"
  i=0; while [ ! -f "$RUN/session.env" ] && [ $i -lt 100 ]; do sleep 0.2; i=$((i+1)); done
  [ -f "$RUN/session.env" ] || { echo "gamescope did not start; see $RUN/gamescope.log" >&2; exit 1; }
  cat "$RUN/session.env"
  i=0; while [ -z "$(game_pids)" ] && [ $i -lt 60 ]; do sleep 1; i=$((i+1)); done
  [ -n "$(game_pids)" ] && echo "game started" || { echo "game exe not seen after 60 s" >&2; exit 1; }
  [ -n "$MUTE" ] && echo "audio: muted (sink tor_mute)"
  ;;
shot)
  session
  OUT="$2"; rm -f "$OUT"
  gamescopectl screenshot "$OUT" >/dev/null 2>&1 || true
  i=0; while [ ! -s "$OUT" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i+1)); done
  [ -s "$OUT" ] || { echo "screenshot failed" >&2; exit 1; }
  [ -n "${3:-}" ] && magick "$OUT" -resize "$3"x "$OUT"
  echo "$OUT"
  ;;
key)
  session; shift
  for k in "$@"; do xdotool keydown "$k"; sleep 0.08; xdotool keyup "$k"; sleep 0.1; done
  ;;
xdo)
  session; shift
  exec xdotool "$@"
  ;;
rec)
  # gamescope publishes its output as a PipeWire video node named "gamescope";
  # x11grab only sees black, because the game presents through Vulkan
  session
  OUT="$2"; SECS="${3:-10}"; rm -f "$OUT"
  # for release clips: TOR_REC_W=1920 TOR_REC_FPS=60 TOR_REC_CRF=12 TOR_REC_PRESET=ultrafast,
  # then encode the cut clip again (ticket 90)
  RW=${TOR_REC_W:-960} FPS=${TOR_REC_FPS:-30} CRF=${TOR_REC_CRF:-24} PRESET=${TOR_REC_PRESET:-medium}
  # Frames arrive unevenly: timed by the clock (videorate), a 60 fps clip repeats one and
  # drops the next, so at 60 every frame is taken as it comes, 1/60 s each
  if [ "$FPS" = 60 ]; then RATE="capssetter caps=video/x-raw,framerate=60/1"; else RATE="videorate ! video/x-raw,framerate=$FPS/1"; fi
  NODE=$(pw-cli ls Node | grep -B4 'node.name = "gamescope"' | sed -n 's/^\s*id \([0-9]*\),.*/\1/p' | head -1)
  [ -n "$NODE" ] || { echo "no gamescope PipeWire node" >&2; exit 1; }
  timeout -s INT "$SECS" gst-launch-1.0 -q -e pipewiresrc path="$NODE" do-timestamp=true \
    ! video/x-raw ! queue max-size-buffers=0 max-size-bytes=2000000000 max-size-time=0 \
    ! $RATE ! videoconvert n-threads=8 ! video/x-raw,format=I420 \
    ! y4menc ! fdsink fd=1 2>/dev/null \
    | ffmpeg -y -loglevel error -i - -vf "scale=$RW:-2" -c:v libx264 -preset "$PRESET" -pix_fmt yuv420p -crf "$CRF" -movflags +faststart "$OUT"
  [ -s "$OUT" ] || { echo "recording failed" >&2; exit 1; }
  echo "$OUT"
  ;;
status)
  echo "game unit: $(systemctl --user is-active "$UNIT" || true)  pad unit: $(systemctl --user is-active "$PAD_UNIT" || true)"
  if [ -n "$(game_pids)" ]; then echo "running: $(game_pids | tr '\n' ' ')"; else echo "not running"; fi
  ;;
stop)
  for u in "$UNIT" "$PAD_UNIT"; do
    systemctl --user stop "$u" 2>/dev/null || true
    systemctl --user reset-failed "$u" 2>/dev/null || true
  done
  rm -f "$RUN/session.env" "$RUN/pad.fifo" "$RUN/pad.fifo.ack"
  if [ -s "$RUN/mute.module" ]; then pactl unload-module "$(cat "$RUN/mute.module")" 2>/dev/null || true; fi
  rm -f "$RUN/mute.module"
  left=$(pgrep -af 'Tactics Ogre Reborn.exe|gamescope --backend headless' || true)
  [ -z "$left" ] && echo "stopped, nothing left" || { echo "still running:"; echo "$left"; }
  ;;
*)
  sed -n '2,22p' "$0"; exit 1 ;;
esac
