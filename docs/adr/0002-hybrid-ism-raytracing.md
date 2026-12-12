# ADR 0002: Źródła pozorne + ray tracing, bez podwójnego liczenia energii

Data: 2026-12-12. Stan: przyjęta.

- Odbicia lustrzane do rzędu K liczy metoda źródeł pozornych (Allen & Berkley). Każde odbicie mnoży amplitudę
  przez sqrt((1-α)(1-s)): zostaje tylko część lustrzana.
- Ray tracing nie rejestruje promieni, które do rzędu K odbijały się wyłącznie lustrzanie. Ta energia jest już w źródłach pozornych.
- Rozpraszanie: promień wybiera kierunek rozproszony (Lambert) z prawdopodobieństwem średniego s grupy pasm, a energia każdego
  pasma jest ważona tak, by oczekiwana część rozproszona wynosiła s pasma. Pasma o bardzo różnym s są śledzone osobnymi promieniami
  (grupy z tolerancją 0,1), bo duże wagi powodowały dryf energii i zbyt szybki zanik (błąd wykryty testem, naprawiony).
- Kalibracja: amplituda dźwięku bezpośredniego 1/d (1 na 1 m); energia promieni ×4π, co odpowiada tej samej normalizacji.
