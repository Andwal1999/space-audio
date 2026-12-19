#!/bin/sh
# Builds the Linux user package SPACE-REVERB-<version>-linux-x64.tar.gz from a plugin build.
# Usage: tools/release/package_linux.sh <build dir> <manual .pdf or .html> <output dir>
# The build must come from Ubuntu 22.04 (glibc 2.35), see docs/dla-programistow.md.
set -eu
BUILD=$1; MANUAL=$2; OUT=$3
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=$(sed -n 's/^project(SPACE VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")
NAME="SPACE-REVERB-$VERSION-linux-x64"
ART="$BUILD/products/space_reverb/SpaceReverb_artefacts/Release"
STAGE="$OUT/$NAME"

rm -rf "$STAGE"; mkdir -p "$STAGE/Biblioteka"
cp -r "$ART/VST3/SPACE REVERB.vst3" "$STAGE/"
cp "$ART/Standalone/SPACE REVERB" "$STAGE/"
strip --strip-unneeded "$STAGE/SPACE REVERB" "$STAGE/SPACE REVERB.vst3/Contents/x86_64-linux/SPACE REVERB.so"
cp -r "$ROOT/data/." "$STAGE/Biblioteka/"
cp -r "$ROOT/examples/scenes" "$STAGE/Biblioteka/sceny"
cp "$MANUAL" "$STAGE/SPACE-REVERB-instrukcja.${MANUAL##*.}"
sed "s/0\.2\.0/$VERSION/g" "$ROOT/installer/linux/INSTALACJA.txt" > "$STAGE/INSTALACJA.txt"
cp "$ROOT/installer/linux/zainstaluj.sh" "$ROOT/installer/linux/odinstaluj.sh" "$STAGE/"
chmod +x "$STAGE/zainstaluj.sh" "$STAGE/odinstaluj.sh" "$STAGE/SPACE REVERB"

(cd "$OUT" && tar czf "$NAME.tar.gz" "$NAME" && sha256sum "$NAME.tar.gz" > "$NAME.tar.gz.sha256")
echo "package_linux: $OUT/$NAME.tar.gz"
