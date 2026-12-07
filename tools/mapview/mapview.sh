#!/bin/sh
# tools/mapview/mapview.sh MAP... [OPTIONS]: mapview.py in the editor's Python (a venv with Pillow,
# analysis/editor/venv, made on first use). See README.md beside it, or --help.
exec "$(dirname "$0")/../editor/python.sh" "$(dirname "$0")/mapview.py" "$@"
