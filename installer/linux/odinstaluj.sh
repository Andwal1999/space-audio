#!/bin/sh
# SPACE REVERB - usunięcie. Presety użytkownika (~/.config/SPACE/SPACE REVERB/Presety) zostają.
rm -rf "$HOME/.vst3/SPACE REVERB.vst3" "$HOME/.local/share/SPACE/SPACE REVERB"
rm -f "$HOME/.local/bin/space-reverb" "$HOME/.local/share/applications/space-reverb.desktop"
echo "Usunięto SPACE REVERB. Twoje presety zostały w ~/.config/SPACE/SPACE REVERB/Presety"
