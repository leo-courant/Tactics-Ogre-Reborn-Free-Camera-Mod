#!/bin/sh
# Start the Hidden Sides editor (ticket 19): tools/editor/run.sh [--port N] [--bg DIR]
# then open http://127.0.0.1:8765/ in a browser.
# First run makes a Python venv with Pillow (for the BC7 atlas) in analysis/editor/venv (python.sh).
# Everything decoded from the game stays in analysis/ (gitignored).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
exec "$HERE/python.sh" "$HERE/serve.py" "$@"
