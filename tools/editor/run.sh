#!/bin/sh
# Start the Hidden Sides editor (ticket 19): tools/editor/run.sh [--port N] [--bg DIR]
# then open http://127.0.0.1:8765/ in a browser.
# First run makes a Python venv with Pillow (for the BC7 atlas) in analysis/editor/venv.
# Everything decoded from the game stays in analysis/ (gitignored).
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VENV="$ROOT/analysis/editor/venv"
if [ ! -x "$VENV/bin/python" ]; then
  python3 -m venv "$VENV"
  "$VENV/bin/pip" install -q pillow
fi
exec "$VENV/bin/python" "$ROOT/tools/editor/serve.py" "$@"
