# ADR 0001: Silnik bez zależności od JUCE

Data: 2026-12-12. Stan: przyjęta.

Silnik (`engine/core`, `engine/physics`, `engine/acoustics`, później `engine/render`) jest czystym C++20.
JUCE jest używany tylko w `products/`.

Powody: testy i narzędzia działają na Linuksie bez GUI; SPACE DELAY użyje tego samego silnika;
zmiana frameworka lub licencji JUCE nie dotyka fizyki.
