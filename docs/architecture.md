# Architektura SPACE (skrót)

Pełny dokument etapu 1: https://claude.ai/artifact/HJiFzkxmFM2LWq2vsHngKR

- Silnik (`engine/`) nie zależy od JUCE. Z opisu sceny (`SceneDesc`, JSON) liczy odpowiedź impulsową.
- Wtyczka (`products/`) tylko odtwarza wynik: splot i linie opóźniające w wątku audio, symulacja w wątkach roboczych.
- Odpowiedź impulsowa = źródła pozorne (wczesne odbicia lustrzane) + ray tracing (pole rozproszone) zsyntezowany do sygnału;
  od etapu 5 poniżej częstotliwości podziału (2 × Schroeder, 60–250 Hz) dźwięk liczy suma modów własnych
  ([ADR 0006](adr/0006-hybrid-modal-geometric.md)).
- Od etapu 6 sala może mieć jeden z 13 kształtów: moduł `engine/geometry` buduje zamkniętą siatkę trójkątów, na której działają
  źródła pozorne (płaskie ściany) i ray tracing (wszystkie, zakrzywione z gładkimi normalnymi). Prostopadłościan zostaje na
  modelu analitycznym. Mody innych kształtów to przybliżenie ([ADR 0007](adr/0007-room-shapes.md)).
- Każda wielkość fizyczna ma etykietę wiarygodności: analityczne, norma, obliczone z modelu, szacowane, poza zakresem.
- Próżnia jest osobnym, dokładnym przypadkiem: cisza w torze symulowanym. Sygnał Dry pozostaje (decyzja Andrzeja, 2026-12-12).

Decyzje: [docs/adr](adr/).
