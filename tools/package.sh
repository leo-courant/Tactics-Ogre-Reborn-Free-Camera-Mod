#!/bin/sh
# Build the release zip:  tools/package.sh  ->  build/tor-free-camera-<version>.zip
#
# Contents, at the zip's root: dinput8.dll, README.txt, LICENSE.txt, and the folder
# tor-free-camera-edits/ with the user's painted tiles from tools/editor
# (mod/edits/*.txt, coordinates only: ticket 19), the story rooms' left out,
# story-rooms.txt (ticket 40), and the cut-out masks of the meshes that need
# one, cutout-*.bin (tickets 34 and 46: one bit a texel, made from the game's atlases at
# build time; no picture in them). Text files get Windows line
# endings. Only the mod's own files: nothing from the game.
# Fails if anything shipped names a path on the build machine, or if
# tools/editor/meshes.py check finds a problem with the edits (it reads the
# game's map files, so it needs the game installed; --bg in MESHES_ARGS).
# Also ships CHANGELOG.md as CHANGELOG.txt, and fails first if its newest
# entry (the first "## X.Y.Z" line) isn't mod/VERSION (ticket 88).
# No tor-free-camera.ini: unzipping over an install would replace the player's
# settings; the mod writes the file when it's missing (ADR 0011, ticket 85).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
VERSION=$(cat mod/VERSION)
TOP=$(sed -n 's/^## *\([^ ]*\).*/\1/p' CHANGELOG.md | head -n 1)
if [ "$TOP" != "$VERSION" ]; then
    echo "package: CHANGELOG.md's newest entry is '${TOP:-none}', mod/VERSION is '$VERSION': add a '## $VERSION' entry at the top" >&2
    exit 1
fi
python3 tools/editor/meshes.py check ${MESHES_ARGS:-}
mod/build.sh
STAGE=build/package
rm -rf "$STAGE"
mkdir -p "$STAGE"
cp build/dinput8.dll "$STAGE/"
crlf() { sed -e 's/\r$//' -e 's/$/\r/' "$1" > "$2"; }
sed "s/@VERSION@/$VERSION/" mod/dist/README.txt > "$STAGE/README.tmp"
crlf "$STAGE/README.tmp" "$STAGE/README.txt"
rm "$STAGE/README.tmp"
crlf LICENSE "$STAGE/LICENSE.txt"
crlf CHANGELOG.md "$STAGE/CHANGELOG.txt"
EDITS=tor-free-camera-edits
# as the game reads them: a mesh line per mesh of the map (tools/editor/same-maps.txt)
tools/editor/python.sh tools/editor/meshes.py export "$STAGE/$EDITS" --crlf ${MESHES_ARGS:-}  # Pillow, for the masks

# Nothing shipped may name the build machine's paths or user (the masks are
# bits of the atlases' alpha, made here: a match in them would be by chance).
# README.txt may say /home/deck/, every Steam Deck's home folder, and nothing
# else of the kind.
USER_NAME=$(id -un)
LEAK="/home/|/var/home|/tmp/|\\\\Users\\\\|$USER_NAME|\.zig-cache"
LEAKS=$(grep -r -a -i -l -E --exclude='cutout-*.bin' --exclude=README.txt "$LEAK" "$STAGE" || true)
if sed 's|/home/deck/||g' "$STAGE/README.txt" | grep -a -i -q -E "$LEAK"; then
    LEAKS="$LEAKS $STAGE/README.txt"
fi
if [ -n "$LEAKS" ]; then
    echo "package: a shipped file names a build-machine path:" $LEAKS >&2
    exit 1
fi

ZIP="build/tor-free-camera-$VERSION.zip"
rm -f "$ZIP"
find "$STAGE" -exec touch -d "2000-01-01 00:00:00" {} +  # same bytes in, same zip out
(cd "$STAGE" && zip -X -q "../$(basename "$ZIP")" dinput8.dll README.txt LICENSE.txt "$EDITS/" \
    $(find "$EDITS" -name '*.txt' -o -name 'cutout-*.bin' | LC_ALL=C sort))
(cd "$STAGE" && zip -X -q "../$(basename "$ZIP")" CHANGELOG.txt)
echo "packaged $ZIP:"
unzip -l "$ZIP"
