# ADR 0003: Etykiety wiarygodności

Data: 2026-12-12. Stan: przyjęta.

Każda wielkość raportowana przez silnik ma etykietę: `analytic`, `standard`, `computed`, `estimated`, `out-of-range`
(`space/core/Confidence.h`). Interfejs pokazuje ją użytkownikowi. RT60/T30/EDT z symulacji to zawsze `computed`, nigdy pomiar.
