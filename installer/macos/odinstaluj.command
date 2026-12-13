#!/bin/sh
# SPACE REVERB - usunięcie na macOS. Presety użytkownika zostają nienaruszone.
set -eu

DATA_DIR="$HOME/Library/Application Support/SPACE/SPACE REVERB"

rm -rf \
  "$HOME/Library/Audio/Plug-Ins/VST3/SPACE REVERB.vst3" \
  "$HOME/Library/Audio/Plug-Ins/Components/SPACE REVERB.component" \
  "$HOME/Applications/SPACE REVERB.app" \
  "$DATA_DIR/Biblioteka" \
  "$DATA_DIR/Instrukcja SPACE REVERB.html" \
  "$DATA_DIR/SPACE-REVERB-instrukcja.pdf"

killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo "Usunięto SPACE REVERB."
echo "Twoje presety (jeśli istnieją) zostały w: $DATA_DIR/Presety"
