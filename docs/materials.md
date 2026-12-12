# Biblioteka materiałów SPACE

Plik wygenerowany poleceniem `spacecli materials` z `data/materials/builtin.json`. Nie edytuj ręcznie.

Wartości: współczynnik pochłaniania w polu rozproszonym (pasma oktawowe, Hz) w powietrzu 20 °C, 101,325 kPa, oraz współczynnik rozpraszania przy 1 kHz.

Oznaczenia: bez znaku = dane z literatury, ᵉ = ekstrapolacja (powielenie najbliższego pasma), ᵐ = model fizyczny, ˢ = szacunek.

## Jak silnik używa tych danych

1. **Tabele z literatury** podają pochłanianie w polu rozproszonym, zmierzone w powietrzu. W każdym paśmie silnik dobiera równoważną rzeczywistą impedancję ściany Z, która daje dokładnie tę wartość (wzór Parisa dla ściany lokalnie reagującej). Z niej wynika zależność od kąta padania: ściana twarda pochłania najwięcej przy padaniu prawie stycznym (cos θ ≈ 1/ζ), a przy padaniu dokładnie stycznym odbija całkowicie. W innym gazie ta sama impedancja ściany jest porównywana z ρc nowego ośrodka (np. hel ma ok. 2,5 razy mniejsze ρc, więc twarde ściany odbijają jeszcze lepiej). To przybliżenie, oznaczone jako szacunek.
2. **Materiały z modelu** (pianki, warstwy ze szczeliną) liczone są modelem Miki (1990) i przenoszeniem impedancji przez warstwy na sztywnej ścianie, dla rzeczywistych ρ i c ośrodka. Wynikiem jest zespolona impedancja, pochłanianie dla każdego kąta i w polu rozproszonym.
3. **Rozpraszanie** bez danych z pomiaru liczone jest z szacowanej chropowatości h (wartość średniokwadratowa) modelem Kirchhoffa (Beckmann i Spizzichino 1963): s = 1 − (1 − e^−a)/a, a = (2kh)², plus minimum 0,05 dla dyfrakcji na krawędziach. Liczba falowa k zależy od prędkości dźwięku w ośrodku.

Źródło tabel: M. Vorländer, *Auralization*, Springer 2008, dodatek A (pochłanianie) i B (rozpraszanie), w transkrypcji biblioteki pyroomacoustics (`pyroomacoustics/data/materials.json`, licencja MIT).

## Twarde powierzchnie

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Twarda powierzchnia (średnia) | `hard_average` | 0.02ᵉ | 0.02 | 0.02 | 0.03 | 0.03 | 0.04 | 0.05 | 0.05 | 0.05ᵉ | 0.05ˢ |

- **Twarda powierzchnia (średnia)** (Hard surface (average)). Średnia dla twardych ścian: cegła, tynk, twarde podłogi.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'hard_surface'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Beton

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Beton surowy | `concrete_rough` | 0.02ᵉ | 0.02 | 0.03 | 0.03 | 0.03 | 0.04 | 0.07 | 0.07 | 0.07ᵉ | 0.06ˢ |
| Beton gładki, niemalowany | `concrete_smooth` | 0.01ᵉ | 0.01 | 0.01 | 0.02 | 0.02 | 0.02 | 0.05 | 0.05 | 0.05ᵉ | 0.05ˢ |

- **Beton surowy** (Rough concrete). Beton bez wykończenia, szorstki.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'rough_concrete'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Beton gładki, niemalowany** (Smooth unpainted concrete). Gładka powierzchnia betonowa.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'unpainted_concrete'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Cegła

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Cegła otynkowana | `brick_rendered` | 0.01ᵉ | 0.01 | 0.02 | 0.02 | 0.03 | 0.03 | 0.04 | 0.04 | 0.04ᵉ | 0.05ˢ |
| Cegła z głęboką spoiną (10 mm) | `brick_deep_joints` | 0.08ᵉ | 0.08 | 0.09 | 0.12 | 0.16 | 0.22 | 0.24 | 0.24 | 0.24ᵉ | 0.07ˢ |

- **Cegła otynkowana** (Rendered brickwork). Mur ceglany pokryty tynkiem.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'brickwork'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Cegła z głęboką spoiną (10 mm)** (Brickwork, 10 mm deep pointing). Gładka cegła ze spoinami cofniętymi o 10 mm; spoiny pochłaniają wysokie tony.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'smooth_brickwork_10mm_pointing'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Kamień

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Kamień wapienny (ściana) | `stone_limestone` | 0.02ᵉ | 0.02 | 0.02 | 0.03 | 0.04 | 0.05 | 0.05 | 0.05 | 0.05ᵉ | 0.09ˢ |
| Marmur (podłoga) | `stone_marble` | 0.01ᵉ | 0.01 | 0.01 | 0.01 | 0.02 | 0.02 | 0.02 | 0.02 | 0.02ᵉ | 0.05ˢ |
| Płytki ceramiczne | `ceramic_tiles` | 0.01ᵉ | 0.01 | 0.01 | 0.01 | 0.02 | 0.02 | 0.02 | 0.02 | 0.02ᵉ | 0.05ˢ |

- **Kamień wapienny (ściana)** (Limestone wall). Ściana z kamienia wapiennego, jak w starych kościołach.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'limestone_wall'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Marmur (podłoga)** (Marble floor). Polerowana posadzka marmurowa.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'marble_floor'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Płytki ceramiczne** (Ceramic tiles). Gładkie płytki ceramiczne, np. łazienka.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceramic_tiles'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Drewno

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Deski 16 mm na legarach | `wood_16mm` | 0.18ᵉ | 0.18 | 0.12 | 0.10 | 0.09 | 0.08 | 0.07 | 0.07 | 0.07ᵉ | 0.05ˢ |
| Boazeria drewniana 12 mm | `wood_lining_12mm` | 0.27ᵉ | 0.27 | 0.23 | 0.22 | 0.15 | 0.10 | 0.07 | 0.06 | 0.06ᵉ | 0.05ˢ |
| Podłoga sceniczna drewniana | `wood_stage_floor` | 0.10ᵉ | 0.10 | 0.07 | 0.06 | 0.06 | 0.06 | 0.06 | 0.06ᵉ | 0.06ᵉ | 0.05ˢ |
| Drzwi drewniane pełne | `wood_door` | 0.14ᵉ | 0.14 | 0.10 | 0.06 | 0.08 | 0.10 | 0.10 | 0.10 | 0.10ᵉ | 0.05ˢ |

- **Deski 16 mm na legarach** (16 mm wood on 40 mm studs). Okładzina z desek 16 mm na legarach 40 mm; deski drgają i pochłaniają basy.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'wood_16mm'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Boazeria drewniana 12 mm** (Wooden lining 12 mm on frame). Boazeria 12 mm na stelażu.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'wooden_lining'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Podłoga sceniczna drewniana** (Wooden stage floor). Dwie warstwy desek 27 mm nad pustką powietrzną.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'stage_floor'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Drzwi drewniane pełne** (Solid wooden door). Pełne drzwi drewniane.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'wooden_door'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Szkło

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Szyba okienna | `glass_window` | 0.10ᵉ | 0.10 | 0.05 | 0.04 | 0.03 | 0.03 | 0.03 | 0.03 | 0.03ᵉ | 0.05ˢ |
| Szyba zespolona (szczelina > 30 mm) | `glass_double` | 0.15ᵉ | 0.15 | 0.05 | 0.03 | 0.03 | 0.02 | 0.02 | 0.02 | 0.02ᵉ | 0.05ˢ |

- **Szyba okienna** (Glass window (0.68 kg/m²)). Pojedyncza szyba okienna; drga przy niskich częstotliwościach.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'glass_window'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Szyba zespolona (szczelina > 30 mm)** (Double glazing, > 30 mm gap). Podwójne szklenie 2–3 mm ze szczeliną ponad 30 mm.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'double_glazing_30mm'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Tynk

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Tynk wapienny, szorstki | `plaster_lime` | 0.02ᵉ | 0.02 | 0.03 | 0.04 | 0.05 | 0.04 | 0.03 | 0.02 | 0.02ᵉ | 0.05ˢ |
| Tynk akustyczny 25 mm | `plaster_acoustic` | 0.17ᵉ | 0.17 | 0.36 | 0.66 | 0.65 | 0.62 | 0.68 | 0.68ᵉ | 0.68ᵉ | 0.05ˢ |

- **Tynk wapienny, szorstki** (Rough lime wash). Szorstki tynk wapienny na masywnej ścianie.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'rough_lime_wash'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Tynk akustyczny 25 mm** (Acoustical plaster 25 mm). Porowaty tynk akustyczny o grubości około 25 mm.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'acoustical_plaster_25mm'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Gips

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Płyta gipsowo-kartonowa 2×13 mm na stelażu | `gypsum_board` | 0.15ᵉ | 0.15 | 0.10 | 0.06 | 0.04 | 0.04 | 0.05 | 0.05 | 0.05ᵉ | 0.05ˢ |
| Sufit z płyt gipsowych na łatach | `gypsum_ceiling` | 0.20ᵉ | 0.20 | 0.15 | 0.10 | 0.08 | 0.04 | 0.02 | 0.02ᵉ | 0.02ᵉ | 0.05ˢ |
| Perforowana płyta gipsowa 27 mm (sufit podwieszany) | `gypsum_perforated` | 0.45ᵉ | 0.45 | 0.55 | 0.60 | 0.90 | 0.86 | 0.75 | 0.75ᵉ | 0.75ᵉ | 0.05ˢ |

- **Płyta gipsowo-kartonowa 2×13 mm na stelażu** (2×13 mm plasterboard on steel frame). Dwie płyty g-k na stelażu, wełna 50 mm w przestrzeni; pochłania basy.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'plasterboard'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Sufit z płyt gipsowych na łatach** (Plasterboard ceiling on battens). Sufit z płyt g-k z dużą przestrzenią powietrzną nad nim.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceiling_plasterboard'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Perforowana płyta gipsowa 27 mm (sufit podwieszany)** (Perforated 27 mm gypsum board, 300 mm from ceiling). Płyta z perforacją 16 %, otwory 4,5 mm, 300 mm pod stropem.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceiling_perforated_gypsum_board'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Metal

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Metal gładki, masywny (szacunek) | `metal_smooth` | 0.01ᵉ | 0.01ˢ | 0.01ˢ | 0.01ˢ | 0.02ˢ | 0.02ˢ | 0.02ˢ | 0.02ˢ | 0.02ᵉ | 0.05ˢ |
| Sufit z paneli metalowych z wypełnieniem | `metal_panel_ceiling` | 0.59ᵉ | 0.59 | 0.80 | 0.82 | 0.65 | 0.27 | 0.23 | 0.23ᵉ | 0.23ᵉ | 0.07ˢ |

- **Metal gładki, masywny (szacunek)** (Smooth massive metal (estimate)). Gruba, gładka blacha lub konstrukcja stalowa. Źródło nie podaje pomiaru metalu; przyjęto wartości gładkiej, nieporowatej, twardej powierzchni (płytki ceramiczne). To szacunek.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceramic_tiles'; przyjęte jako szacunek dla gładkiego metalu
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Sufit z paneli metalowych z wypełnieniem** (Metal panel ceiling with absorber backing). Panele metalowe 85 mm ze szczelinami 15 mm, za nimi płyty akustyczne 20 mm, pustka 35 cm.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceiling_metal_panel'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Dywan

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Wykładzina cienka przyklejona do betonu | `carpet_thin` | 0.02ᵉ | 0.02 | 0.04 | 0.08 | 0.20 | 0.35 | 0.40 | 0.40ᵉ | 0.40ᵉ | 0.05ˢ |
| Dywan tuftowany 9 mm na filcu | `carpet_tufted` | 0.08ᵉ | 0.08 | 0.08 | 0.30 | 0.60 | 0.75 | 0.80 | 0.80 | 0.80ᵉ | 0.06ˢ |
| Dywan bawełniany | `carpet_cotton` | 0.07ᵉ | 0.07 | 0.31 | 0.49 | 0.81 | 0.66 | 0.54 | 0.48 | 0.48ᵉ | 0.06ˢ |

- **Wykładzina cienka przyklejona do betonu** (Thin carpet cemented to concrete). Cienka wykładzina klejona do betonu.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'carpet_thin'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Dywan tuftowany 9 mm na filcu** (9 mm tufted pile carpet on felt underlay). Gruby dywan na podkładzie filcowym.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'carpet_tufted_9m'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Dywan bawełniany** (Cotton carpet). Dywan bawełniany.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'carpet_cotton'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Zasłony

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Zasłona aksamitna, napięta | `curtain_velvet` | 0.05ᵉ | 0.05 | 0.12 | 0.35 | 0.45 | 0.38 | 0.36 | 0.36 | 0.36ᵉ | 0.06ˢ |
| Zasłona bawełniana, 130 mm od ściany | `curtain_cotton` | 0.30ᵉ | 0.30 | 0.45 | 0.65 | 0.56 | 0.59 | 0.71 | 0.71 | 0.71ᵉ | 0.26ˢ |
| Zasłona marszczona, 15 cm od ściany | `curtain_folded` | 0.12ᵉ | 0.12 | 0.60 | 0.98 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00ᵉ | 0.45ˢ |

- **Zasłona aksamitna, napięta** (Tight velvet curtains). Ciężki aksamit napięty bez fałd.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'curtains_velvet'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Zasłona bawełniana, 130 mm od ściany** (Cotton curtains 0.5 kg/m², 130 mm from wall). Bawełna 0,5 kg/m², marszczona do 3/4 powierzchni, 130 mm od ściany.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'curtains_cotton_0.5'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Zasłona marszczona, 15 cm od ściany** (Curtain fabric, folded, 15 cm from wall). Gęsto marszczona tkanina zasłonowa 15 cm od ściany; bardzo silne pochłanianie.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'curtains_fabric_folded'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Tkanina

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Tkanina bawełniana pofałdowana | `fabric_cotton` | 0.03ᵉ | 0.03 | 0.12 | 0.15 | 0.27 | 0.37 | 0.42 | 0.42ᵉ | 0.42ᵉ | 0.11ˢ |
| Filc igłowany 5 mm na betonie | `fabric_felt` | 0.02ᵉ | 0.02 | 0.02 | 0.05 | 0.15 | 0.30 | 0.40 | 0.40 | 0.40ᵉ | 0.05ˢ |

- **Tkanina bawełniana pofałdowana** (Cotton cloth 0.33 kg/m², folded). Tkanina 0,33 kg/m² pofałdowana do 7/8 powierzchni.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'curtains_cotton_0.33'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Filc igłowany 5 mm na betonie** (Needle felt 5 mm on concrete). Filc 5 mm przyklejony do betonu.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'felt_5mm'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Materiały akustyczne

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Panel akustyczny z wełną skalną, obity tkaniną | `acoustic_panel` | 0.21ᵉ | 0.21 | 0.66 | 1.00 | 1.00 | 0.97 | 0.98 | 0.98 | 0.98ᵉ | 0.05ˢ |
| Wełna mineralna 50 mm, 40 kg/m³ | `acoustic_mineral_wool` | 0.23ᵉ | 0.23 | 0.59 | 0.86 | 0.86 | 0.86 | 0.86 | 0.86 | 0.86ᵉ | 0.05ˢ |
| Akustyczna płyta sufitowa | `acoustic_ceiling_tile` | 0.49ᵉ | 0.49 | 0.53 | 0.53 | 0.75 | 0.92 | 0.99 | 0.99ᵉ | 0.99ᵉ | 0.05ˢ |
| Dyfuzor QRD (drewno) | `acoustic_diffuser_qrd` | 0.18ᵉ | 0.18ˢ | 0.12ˢ | 0.10ˢ | 0.09ˢ | 0.08ˢ | 0.07ˢ | 0.07ˢ | 0.07ᵉ | 0.95 |

- **Panel akustyczny z wełną skalną, obity tkaniną** (Fabric-covered rockwool panel (8 pcf)). Panel z wełny skalnej (ok. 130 kg/m³) obity tkaniną.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'panel_fabric_covered_8pcf'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Wełna mineralna 50 mm, 40 kg/m³** (Rockwool 50 mm, 40 kg/m³). Płyta z wełny mineralnej 50 mm.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'rockwool_50mm_40kgm3'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Akustyczna płyta sufitowa** (Fissured ceiling tile). Mineralna płyta sufitowa z rowkami.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceiling_fissured_tile'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Dyfuzor QRD (drewno)** (QRD diffuser (wood)). Dyfuzor kwadratowo-resztowy z drewna. Rozpraszanie z pomiaru; pochłanianie przyjęto jak dla desek 16 mm (szacunek).
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'wood_16mm'; przyjęte jako szacunek dla dyfuzora drewnianego
  - Rozpraszanie: Vorländer M., Auralization (Springer 2008), Appendix B, tabela współczynników rozpraszania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'rpg_qrd'

## Pianka absorpcyjna

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pianka melaminowa klinowa | `foam_melamine_wedge` | 0.12ᵉ | 0.12 | 0.33 | 0.83 | 0.97 | 0.98 | 0.95 | 0.95ᵉ | 0.95ᵉ | 0.26ˢ |
| Wiszące panele z pianki | `foam_hanging_panels` | 0.25ᵉ | 0.25 | 0.45 | 0.80 | 0.90 | 0.85 | 0.80 | 0.80ᵉ | 0.80ᵉ | 0.73ˢ |
| Pianka poliuretanowa 50 mm (model fizyczny) | `foam_pu_50mm` | 0.04ᵐ | 0.11ᵐ | 0.25ᵐ | 0.50ᵐ | 0.76ᵐ | 0.92ᵐ | 0.90ᵐ | 0.92ᵐ | 0.92ᵐ | 0.05ˢ |
| Pianka 50 mm + szczelina 100 mm (model fizyczny) | `foam_pu_50mm_gap` | 0.16ᵐ | 0.40ᵐ | 0.72ᵐ | 0.91ᵐ | 0.84ᵐ | 0.87ᵐ | 0.92ᵐ | 0.90ᵐ | 0.92ᵐ | 0.05ˢ |

- **Pianka melaminowa klinowa** (Wedge-shaped melamine foam). Klinowe płyty z pianki melaminowej.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'ceiling_melamine_foam'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Wiszące panele z pianki** (Hanging foam absorber panels (400 mm deep, 400 mm apart)). Pionowe panele z pianki 400 mm, rozstaw 400 mm.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'hanging_absorber_panels_1'
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Pianka poliuretanowa 50 mm (model fizyczny)** (Polyurethane foam 50 mm (physical model)). Liczona z modelu fizycznego Miki (1990): warstwa porowata 50 mm na sztywnej ścianie. Opór przepływu 10 kPa·s/m² to typowa wartość dla miękkiej pianki (szacunek). Zależy od gazu w pomieszczeniu.
  - Pochłanianie: Model Miki Y., J. Acoust. Soc. Jpn. (E) 11(1), 1990; impedancja warstwowa (Cox & D'Antonio, Acoustic Absorbers and Diffusers, 3rd ed., rozdz. 2 i 5); opór przepływu: szacunek
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05
- **Pianka 50 mm + szczelina 100 mm (model fizyczny)** (PU foam 50 mm with 100 mm air gap (physical model)). Ta sama pianka zawieszona 100 mm przed ścianą. Szczelina powietrzna przesuwa pochłanianie w stronę basów. Model Miki, opór przepływu: szacunek.
  - Pochłanianie: Model Miki Y., J. Acoust. Soc. Jpn. (E) 11(1), 1990; impedancja warstwowa (Cox & D'Antonio, Acoustic Absorbers and Diffusers, 3rd ed., rozdz. 2 i 5); opór przepływu: szacunek
  - Rozpraszanie: Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05

## Publiczność

| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Puste fotele tapicerowane | `seats_upholstered_empty` | 0.44ᵉ | 0.44 | 0.60 | 0.77 | 0.89 | 0.82 | 0.70 | 0.70 | 0.70ᵉ | 0.60 |
| Publiczność w fotelach tapicerowanych | `audience_upholstered` | 0.72ᵉ | 0.72 | 0.82 | 0.91 | 0.93 | 0.94 | 0.87 | 0.87ᵉ | 0.87ᵉ | 0.60 |

- **Puste fotele tapicerowane** (Empty chairs upholstered with cloth). Puste krzesła z tapicerką materiałową (2 miejsca na m²).
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'chairs_upholstered_cloth'
  - Rozpraszanie: Vorländer M., Auralization (Springer 2008), Appendix B, tabela współczynników rozpraszania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'theatre_audience'
- **Publiczność w fotelach tapicerowanych** (Audience in moderately upholstered chairs). Ludzie na umiarkowanie tapicerowanych fotelach 0,85 × 0,63 m.
  - Pochłanianie: Vorländer M., Auralization (Springer 2008), Appendix A, tabela współczynników pochłaniania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'audience_upholstered_chairs_1'
  - Rozpraszanie: Vorländer M., Auralization (Springer 2008), Appendix B, tabela współczynników rozpraszania; transkrypcja: pyroomacoustics data/materials.json (licencja MIT), pozycja 'theatre_audience'

