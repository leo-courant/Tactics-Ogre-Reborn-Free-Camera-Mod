#!/bin/sh
# Build the release zip:  tools/package.sh  ->  build/tor-free-camera-<version>.zip
#
# Contents, at the zip's root: dinput8.dll, tor-free-camera.ini (the defaults,
# the same file the DLL embeds), README.txt, LICENSE.txt, and the folder
# tor-free-camera-edits/ with the user's painted tiles from tools/editor
# (mod/edits/*.txt, coordinates only: ticket 19), the story rooms' left out,
# and story-rooms.txt (ticket 40). Text files get Windows line
# endings. Only the mod's own files: nothing from the game.
# Fails if anything shipped names a path on the build machine, or if
# tools/editor/meshes.py check finds a problem with the edits (it reads the
# game's map files, so it needs the game installed; --bg in MESHES_ARGS).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
VERSION=$(cat mod/VERSION)
python3 tools/editor/meshes.py check ${MESHES_ARGS:-}
mod/build.sh
STAGE=build/package
rm -rf "$STAGE"
mkdir -p "$STAGE"
cp build/dinput8.dll "$STAGE/"
cp mod/tor-free-camera.ini "$STAGE/"
crlf() { sed -e 's/\r$//' -e 's/$/\r/' "$1" > "$2"; }
sed "s/@VERSION@/$VERSION/" mod/dist/README.txt > "$STAGE/README.tmp"
crlf "$STAGE/README.tmp" "$STAGE/README.txt"
rm "$STAGE/README.tmp"
crlf LICENSE "$STAGE/LICENSE.txt"
EDITS=tor-free-camera-edits
# as the game reads them: a mesh line per mesh of the map (tools/editor/same-maps.txt)
python3 tools/editor/meshes.py export "$STAGE/$EDITS" --crlf ${MESHES_ARGS:-}

# Nothing shipped may name the build machine's paths or user.
USER_NAME=$(id -un)
if grep -r -a -i -E "/home/|/var/home|/tmp/|\\\\Users\\\\|$USER_NAME|\.zig-cache" "$STAGE" >/dev/null; then
    echo "package: a shipped file names a build-machine path:" >&2
    grep -r -a -i -l -E "/home/|/var/home|/tmp/|\\\\Users\\\\|$USER_NAME|\.zig-cache" "$STAGE" >&2
    exit 1
fi

ZIP="build/tor-free-camera-$VERSION.zip"
rm -f "$ZIP"
find "$STAGE" -exec touch -d "2000-01-01 00:00:00" {} +  # same bytes in, same zip out
(cd "$STAGE" && zip -X -q "../$(basename "$ZIP")" dinput8.dll tor-free-camera.ini README.txt LICENSE.txt "$EDITS/" \
    $(find "$EDITS" -name '*.txt' | LC_ALL=C sort))
echo "packaged $ZIP:"
unzip -l "$ZIP"
