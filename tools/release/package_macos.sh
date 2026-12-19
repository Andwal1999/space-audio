#!/bin/bash
# Builds the macOS installer SPACE-REVERB-<version>-macos.pkg (VST3 + AU + Standalone, universal
# arm64 + x86_64) from a plugin build made with the macos-universal preset.
# Usage: tools/release/package_macos.sh <build dir> <manual .html or .pdf> <output dir>
# Without an Apple Developer ID the bundles are signed ad hoc and the .pkg is unsigned: Gatekeeper
# asks the user to allow it once (installer/macos/INSTALACJA-macOS.txt).
set -euo pipefail
BUILD=$1; MANUAL=$2; OUT=$3
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=$(sed -n 's/^project(SPACE VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")
NAME="SPACE-REVERB-$VERSION-macos"
ART="$BUILD/products/space_reverb/SpaceReverb_artefacts/Release"
WORK="$OUT/pkgwork"
PAYLOAD="$WORK/root"
LIB="$PAYLOAD/Library/Application Support/SPACE/SPACE REVERB"

rm -rf "$WORK"; mkdir -p "$PAYLOAD/Library/Audio/Plug-Ins/VST3" "$PAYLOAD/Library/Audio/Plug-Ins/Components" \
  "$PAYLOAD/Applications" "$LIB/Biblioteka"
cp -R "$ART/VST3/SPACE REVERB.vst3" "$PAYLOAD/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/AU/SPACE REVERB.component" "$PAYLOAD/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/Standalone/SPACE REVERB.app" "$PAYLOAD/Applications/"
cp -R "$ROOT/data/." "$LIB/Biblioteka/"
cp -R "$ROOT/examples/scenes" "$LIB/Biblioteka/sceny"
cp "$MANUAL" "$LIB/SPACE-REVERB-instrukcja.${MANUAL##*.}"

# Ad hoc signature: no Developer ID, but a complete bundle signature is required on Apple Silicon.
for b in "$PAYLOAD/Library/Audio/Plug-Ins/VST3/SPACE REVERB.vst3" \
         "$PAYLOAD/Library/Audio/Plug-Ins/Components/SPACE REVERB.component" \
         "$PAYLOAD/Applications/SPACE REVERB.app"; do
  codesign --force --deep --sign - "$b"
  codesign --verify --deep --strict "$b"
  lipo -info "$b/Contents/MacOS/"*
done

# Bundles must land exactly where we put them (not "relocated" to another copy with the same id).
pkgbuild --analyze --root "$PAYLOAD" "$WORK/components.plist"
i=0
while plutil -extract "$i" xml1 -o /dev/null "$WORK/components.plist" 2>/dev/null; do
  plutil -replace "$i.BundleIsRelocatable" -bool false "$WORK/components.plist"
  i=$((i + 1))
done

mkdir -p "$WORK/scripts"
cp "$ROOT/installer/macos/postinstall" "$WORK/scripts/postinstall"
chmod +x "$WORK/scripts/postinstall"
pkgbuild --root "$PAYLOAD" --component-plist "$WORK/components.plist" --scripts "$WORK/scripts" \
  --identifier audio.space.reverb.pkg --version "$VERSION" --install-location / "$WORK/component.pkg"

mkdir -p "$WORK/resources"
sed "s/@VERSION@/$VERSION/g" "$ROOT/installer/macos/welcome.html" > "$WORK/resources/welcome.html"
sed "s/@VERSION@/$VERSION/g" "$ROOT/installer/macos/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" --package-path "$WORK" "$OUT/$NAME.pkg"

sed "s/@VERSION@/$VERSION/g" "$ROOT/installer/macos/INSTALACJA-macOS.txt" > "$OUT/INSTALACJA-macOS.txt"
(cd "$OUT" && shasum -a 256 "$NAME.pkg" > "$NAME.pkg.sha256")
rm -rf "$WORK"
echo "package_macos: $OUT/$NAME.pkg"
