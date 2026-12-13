#!/bin/sh
# Buduje gotową paczkę dystrybucyjną SPACE REVERB dla macOS (.dmg i .zip).
# Użycie:
#   installer/macos/buduj-paczke.sh <build_dir> <version> <manual_html> <out_dir>
# Przykład:
#   installer/macos/buduj-paczke.sh build/macos-universal 0.2.0 build/manual/instrukcja.html build/installer
set -eu

if [ "$#" -lt 4 ]; then
  echo "Użycie: $0 <build_dir> <version> <manual_html> <out_dir>" >&2
  exit 2
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILD_DIR="$1"
VERSION="$2"
MANUAL_HTML="$3"
OUT_DIR="$4"

ARTEFACTS="$BUILD_DIR/products/space_reverb/SpaceReverb_artefacts/Release"
PKG_NAME="SPACE-REVERB-${VERSION}-macOS-universal"
STAGE_ROOT="$OUT_DIR/stage"
STAGE="$STAGE_ROOT/$PKG_NAME"

rm -rf "$STAGE_ROOT"
mkdir -p "$STAGE" "$OUT_DIR"

for item in "VST3/SPACE REVERB.vst3" "AU/SPACE REVERB.component" "Standalone/SPACE REVERB.app"; do
  src="$ARTEFACTS/$item"
  if [ ! -d "$src" ]; then
    echo "Błąd: brak zbudowanego artefaktu: $src" >&2
    exit 1
  fi
  cp -R "$src" "$STAGE/"
done

# Biblioteka materiałów, presetów (do wglądu) i przykładowych scen.
mkdir -p "$STAGE/Biblioteka/sceny"
cp -R "$REPO_ROOT/data/"* "$STAGE/Biblioteka/"
cp -R "$REPO_ROOT/examples/scenes/"* "$STAGE/Biblioteka/sceny/"

# Instrukcja użytkownika.
if [ ! -f "$MANUAL_HTML" ]; then
  echo "Błąd: brak pliku instrukcji: $MANUAL_HTML" >&2
  exit 1
fi
cp "$MANUAL_HTML" "$STAGE/Instrukcja SPACE REVERB.html"

# Skrypty instalacyjne i opis.
sed "s/@VERSION@/$VERSION/g" "$SCRIPT_DIR/INSTALACJA.txt" > "$STAGE/INSTALACJA.txt"
cp "$SCRIPT_DIR/zainstaluj.command" "$STAGE/zainstaluj.command"
cp "$SCRIPT_DIR/odinstaluj.command" "$STAGE/odinstaluj.command"
chmod +x "$STAGE/zainstaluj.command" "$STAGE/odinstaluj.command"

# Podpis ad-hoc (wymagany przez Apple Silicon, nawet bez płatnego certyfikatu Apple Developer ID).
for bundle in \
  "$STAGE/SPACE REVERB.vst3" \
  "$STAGE/SPACE REVERB.component" \
  "$STAGE/SPACE REVERB.app"; do
  codesign --force --deep --sign - "$bundle"
done

# Weryfikacja architektur.
for bin in \
  "$STAGE/SPACE REVERB.vst3/Contents/MacOS/SPACE REVERB" \
  "$STAGE/SPACE REVERB.component/Contents/MacOS/SPACE REVERB" \
  "$STAGE/SPACE REVERB.app/Contents/MacOS/SPACE REVERB"; do
  echo "Architektury ($bin): $(lipo -archs "$bin")"
done

# Tworzenie archiwum .zip (ditto zachowuje strukturę pakietów macOS i uprawnienia wykonywalności).
ZIP_OUT="$OUT_DIR/${PKG_NAME}.zip"
rm -f "$ZIP_OUT"
ditto -c -k --sequesterRsrc --keepParent "$STAGE" "$ZIP_OUT"

# Tworzenie obrazu dysku .dmg.
DMG_OUT="$OUT_DIR/${PKG_NAME}.dmg"
rm -f "$DMG_OUT"
hdiutil create -volname "SPACE REVERB ${VERSION}" -srcfolder "$STAGE" -ov -format UDZO "$DMG_OUT"

echo "Gotowe paczki macOS:"
ls -lh "$DMG_OUT" "$ZIP_OUT"
