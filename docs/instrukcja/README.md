# Instrukcja użytkownika SPACE REVERB – źródła

Ten katalog to **źródło instrukcji użytkownika** (po polsku). Z plików `NN-*.md` (w kolejności numerów)
skrypt `tools/docs/build_manual.py` składa jeden plik `instrukcja.html` z wbudowanymi ilustracjami.
Instalator kopiuje go do katalogu programu i dodaje skrót „Instrukcja SPACE REVERB” w menu Start.

Jak aktualizować (dla wątków dodających funkcje):

1. Nowa funkcja = dopisz akapit w rozdziale, którego dotyczy, albo nowy plik `NN-nazwa.md`
   (numer decyduje o kolejności). Pierwszy nagłówek `#` pliku to tytuł rozdziału w spisie treści.
2. Funkcja jeszcze niegotowa jest opisana w ramce `> **W przygotowaniu:** …`. Gdy trafi do `main`,
   zamień ramkę na opis. Nie opisuj funkcji, których nie ma (zasada projektu: bez udawanych funkcji).
3. Zrzuty ekranu są w `img/`. Odświeżenie: `tools/docs/update_screenshots.sh` (Linux, xvfb)
   albo pobierz katalog `screenshots/` z artefaktu Windows w CI i skopiuj pliki do `img/`.
4. Podgląd: `python3 tools/docs/build_manual.py build/manual/instrukcja.html` i otwórz plik w przeglądarce.
   Skrypt kończy się błędem, gdy obrazek, do którego odwołuje się tekst, nie istnieje.

Nazwy w instrukcji muszą zgadzać się z tekstami w `products/space_reverb/Source/ui/Strings.cpp`.
