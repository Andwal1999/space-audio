#!/bin/sh
# SPACE REVERB - instalacja dla bieżącego użytkownika (bez sudo).
set -e
cd "$(dirname "$0")"
DANE="$HOME/.local/share/SPACE/SPACE REVERB"

mkdir -p "$HOME/.vst3" "$DANE" "$HOME/.local/bin" "$HOME/.local/share/applications"
rm -rf "$HOME/.vst3/SPACE REVERB.vst3"
cp -r "SPACE REVERB.vst3" "$HOME/.vst3/"
cp "SPACE REVERB" "$DANE/SPACE REVERB"
chmod +x "$DANE/SPACE REVERB"
rm -rf "$DANE/Biblioteka"; cp -r Biblioteka "$DANE/"
cp SPACE-REVERB-instrukcja.pdf "$DANE/"
ln -sf "$DANE/SPACE REVERB" "$HOME/.local/bin/space-reverb"
cat > "$HOME/.local/share/applications/space-reverb.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=SPACE REVERB
Comment=Fizyczna symulacja akustyczna
Exec="$DANE/SPACE REVERB"
Icon=audio-x-generic
Categories=AudioVideo;Audio;
Terminal=false
DESK

echo "Zainstalowano:"
echo "  wtyczka VST3:  $HOME/.vst3/SPACE REVERB.vst3"
echo "  program:       $DANE/SPACE REVERB  (polecenie: space-reverb, menu aplikacji: SPACE REVERB)"
echo "  biblioteka:    $DANE/Biblioteka"
echo "Uruchom ponownie DAW albo każ mu przeskanować wtyczki."
