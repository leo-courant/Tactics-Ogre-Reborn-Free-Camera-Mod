#!/bin/sh
# The editor's Python: tools/editor/python.sh ARGS... runs python3 ARGS... in a venv with Pillow
# (analysis/editor/venv, made on first use). Pillow decodes the BC7 atlas: the editor's pictures,
# and the cut-out masks meshes.py export writes for floating maps (ticket 34).
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VENV="$ROOT/analysis/editor/venv"
if [ ! -x "$VENV/bin/python" ]; then
  python3 -m venv "$VENV"
  "$VENV/bin/pip" install -q pillow
fi
exec "$VENV/bin/python" "$@"
