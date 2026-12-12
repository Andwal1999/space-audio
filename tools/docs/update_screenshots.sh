#!/usr/bin/env bash
# Regenerate the manual's screenshots (docs/instrukcja/img) from the real editor, on Linux.
# Needs the plugin build (JUCE Linux deps) and xvfb:
#   sudo apt-get install -y xvfb libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libfreetype-dev libasound2-dev libfontconfig1-dev libgl1-mesa-dev
# On Windows: download screenshots/ from the CI artifact SPACE-REVERB-windows-x64 and copy the PNGs to docs/instrukcja/img.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
build="${1:-$root/build/plugin}"
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPACE_BUILD_PLUGIN=ON -DSPACE_BUILD_TESTS=OFF
cmake --build "$build" --target SpaceReverbEditorSnapshot -j
exe="$build/products/space_reverb/SpaceReverbEditorSnapshot_artefacts/Release/SpaceReverbEditorSnapshot"
xvfb-run -a -s "-screen 0 1600x1000x24" "$exe" "$root/docs/instrukcja/img"
