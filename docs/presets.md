# Presety SPACE REVERB

Preset to pełny opis przestrzeni: geometria (kształt sali i jego parametry), materiały wszystkich powierzchni, ośrodek
(gaz, domieszka, temperatura, wilgotność, ciśnienie), położenie źródła i słuchacza, rozstaw mikrofonów, tryb i wartości
kreatywne. Presety **nie zmieniają** Dry, Wet ani jakości symulacji: to ustawienia sesji, nie przestrzeni.

## Biblioteka wbudowana

Plik `data/presets/builtin.json` (wkompilowany we wtyczkę). 36 presetów:

- **Pomieszczenia**: Małe studio, Kabina wokalna, Salon, Studio nagrań, Sala koncertowa, Katedra, Kamienna komora,
  Hala przemysłowa, Duża aula, Drewniany pokój, Tunel, Próżnia. Katedra, Sala koncertowa, Hala przemysłowa i Tunel używają kształtów sal z etapu 6, reszta to prostopadłościany.
- **Eksperymentalne gazy**: Kamienna komora z helem, Sala koncertowa w ksenonie, Studio w wodorze, Heliox 80/20,
  Piwnica z suchym CO₂, Rozrzedzone powietrze (10 kPa), Sprężone powietrze (1 MPa).
- **Ciecze**: Basen pod wodą, Stalowy zbiornik z wodą, Podwodna grota morska, Bałtycki basen portowy, Ciężka woda
  w betonie, Zbiornik z ciekłym azotem, Komora ciekłego argonu, Zbiornik LNG, LPG w murowanym zbiorniku, Kadź z
  kwasem siarkowym, Szklany zbiornik z kwasem octowym.
- **Kreatywne** (tryb KREATYWNY): Przestrzeń nieskończona, Zamrożona katedra, Rozciągnięty drewniany pokój,
  Gigantyczna kamienna komora, Lustrzana sala, Ciemne ściany.

Czasy pogłosu każdego presetu (z modelu) wypisuje `SpaceReverbPresetRender --out DIR` w `DIR/summary.md`.

## Biblioteka instrumentalna (etap 11)

Plik `data/presets/instrumenty.json` (też wkompilowany; wczytywany po `builtin.json`, więc w menu stoi pod presetami
przestrzeni). 55 presetów w 8 kategoriach: Wokal męski, Wokal żeński, Perkusja, Gitary, Bas, Klawisze i fortepian,
Smyczki i orkiestra, Efekty specjalne. Każdy preset ma pole `purpose` (przeznaczenie i sugerowany poziom Wet), które
wtyczka pokazuje pod opisem w podpowiedzi listy. Projekt, pomiary i ograniczenia: [presets-instrumenty.md](presets-instrumenty.md).

## Własne presety

Przycisk **Zapisz...** zapisuje bieżącą przestrzeń do pliku `.spacepreset` (JSON) w folderze
`%APPDATA%\SPACE\SPACE REVERB\Presety` (Windows). Przycisk **Folder** otwiera ten folder; pliki można kopiować między
komputerami. **Usuń** usuwa wybrany własny preset (wbudowanych nie można usunąć). Nazwa bieżącego presetu zapisuje się
w projekcie DAW; po zmianie dowolnego parametru przestrzeni lista pokazuje „(zmieniony)”.

## Format

```json
{
  "format": "space-reverb-preset", "version": 1, "name": "Moja sala",
  "purpose": "(opcjonalne) przeznaczenie, pokazywane pod opisem",
  "values": { "room_length": 12.0, "walls_material": "stone_limestone", "wall_back_material": "same",
              "medium": "helium", "admixture": "none", "temperature": 20.0, "pressure": 101.3,
              "source_x": 0.25, "listener_x": 0.7, "mode": "physical", "creative_room_scale": 1.0 }
}
```

- Liczby w jednostkach parametrów (m, °C, %, kPa, ms, ×). Położenia źródła i słuchacza jako ułamek wymiaru sali (0..1).
- Wybory jako stałe klucze: materiały jako identyfikatory z `data/materials/builtin.json` (`same` = jak „Ściany”),
  ośrodek `air`, `vacuum`, `helium`, `hydrogen`, `nitrogen`, `oxygen`, `carbon_dioxide`, `argon`, `neon`, `krypton`,
  `xenon`, domieszka `none` lub klucz gazu, tryb `physical` / `creative`.
- Brakujący parametr przyjmuje wartość domyślną, nieznany klucz jest pomijany. Dzięki temu presety działają po dodaniu
  nowych materiałów, gazów czy kształtów sal (etap 6).
