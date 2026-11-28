#!/bin/sh
# Build the release zip:  tools/package.sh  ->  build/tor-free-camera-<version>.zip
#
# Contents (flat, at the zip's root): dinput8.dll, tor-free-camera.ini (the
# defaults, the same file the DLL embeds), README.txt and LICENSE.txt, with
# Windows line endings. Only the mod's own files: nothing from the game.
# Fails if anything shipped names a path on the build machine.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
VERSION=$(cat mod/VERSION)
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

# Nothing shipped may name the build machine's paths or user.
USER_NAME=$(id -un)
if grep -a -i -E "/home/|/var/home|/tmp/|\\\\Users\\\\|$USER_NAME|\.zig-cache" "$STAGE"/* >/dev/null; then
    echo "package: a shipped file names a build-machine path:" >&2
    grep -a -i -l -E "/home/|/var/home|/tmp/|\\\\Users\\\\|$USER_NAME|\.zig-cache" "$STAGE"/* >&2
    exit 1
fi

ZIP="build/tor-free-camera-$VERSION.zip"
rm -f "$ZIP"
touch -d "2000-01-01 00:00:00" "$STAGE"/*  # same bytes in, same zip out
(cd "$STAGE" && zip -X -q "../$(basename "$ZIP")" dinput8.dll tor-free-camera.ini README.txt LICENSE.txt)
echo "packaged $ZIP:"
unzip -l "$ZIP"
