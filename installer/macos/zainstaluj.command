#!/bin/sh
# SPACE REVERB - instalacja na macOS dla bieżącego użytkownika (bez sudo).
set -eu

SRC="$(cd "$(dirname "$0")" && pwd)"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
APP_DIR="$HOME/Applications"
DATA_DIR="$HOME/Library/Application Support/SPACE/SPACE REVERB"

echo "Instaluję SPACE REVERB dla użytkownika $(whoami)..."

mkdir -p "$VST3_DIR" "$AU_DIR" "$APP_DIR" "$DATA_DIR"

if [ -d "$SRC/SPACE REVERB.vst3" ]; then
  rm -rf "$VST3_DIR/SPACE REVERB.vst3"
  cp -R "$SRC/SPACE REVERB.vst3" "$VST3_DIR/"
fi

if [ -d "$SRC/SPACE REVERB.component" ]; then
  rm -rf "$AU_DIR/SPACE REVERB.component"
  cp -R "$SRC/SPACE REVERB.component" "$AU_DIR/"
fi

if [ -d "$SRC/SPACE REVERB.app" ]; then
  rm -rf "$APP_DIR/SPACE REVERB.app"
  cp -R "$SRC/SPACE REVERB.app" "$APP_DIR/"
fi

if [ -d "$SRC/Biblioteka" ]; then
  rm -rf "$DATA_DIR/Biblioteka"
  cp -R "$SRC/Biblioteka" "$DATA_DIR/"
fi

if [ -f "$SRC/Instrukcja SPACE REVERB.html" ]; then
  cp "$SRC/Instrukcja SPACE REVERB.html" "$DATA_DIR/"
fi

if [ -f "$SRC/SPACE-REVERB-instrukcja.pdf" ]; then
  cp "$SRC/SPACE-REVERB-instrukcja.pdf" "$DATA_DIR/"
fi

# Zdejmij flagę kwarantanny Gatekeepera z zainstalowanych paczek (wtyczka bez płatnego podpisu Apple Developer ID).
for bundle in \
  "$VST3_DIR/SPACE REVERB.vst3" \
  "$AU_DIR/SPACE REVERB.component" \
  "$APP_DIR/SPACE REVERB.app"; do
  if [ -e "$bundle" ]; then
    xattr -dr com.apple.quarantine "$bundle" 2>/dev/null || true
  fi
done

# Odśwież rejestr Audio Unit (Logic Pro / GarageBand).
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo ""
echo "Zainstalowano SPACE REVERB:"
[ -d "$VST3_DIR/SPACE REVERB.vst3" ] && echo "  wtyczka VST3:        $VST3_DIR/SPACE REVERB.vst3"
[ -d "$AU_DIR/SPACE REVERB.component" ] && echo "  wtyczka Audio Unit:  $AU_DIR/SPACE REVERB.component"
[ -d "$APP_DIR/SPACE REVERB.app" ] && echo "  program Standalone:  $APP_DIR/SPACE REVERB.app"
echo "  biblioteka/instrukcja: $DATA_DIR"
echo "  Twoje presety:       $DATA_DIR/Presety"
echo ""
echo "Uruchom ponownie DAW (albo każ mu przeskanować wtyczki)."
echo "W Logic Pro / GarageBand, jeśli wtyczka AU nie pojawi się od razu, wyloguj się i zaloguj ponownie."
