# Instalacja i odinstalowanie

## Instalacja

1. Uruchom plik `SPACE-REVERB-…-Windows-x64-instalator.exe`.
2. **Ostrzeżenie Windows SmartScreen.** Instalator nie ma (jeszcze) podpisu cyfrowego, dlatego Windows może pokazać
   niebieskie okno „System Windows ochronił Twój komputer”. Kliknij **Więcej informacji**, a potem **Uruchom mimo to**.
   To normalne dla programów bez płatnego certyfikatu wydawcy. Pobieraj instalator wyłącznie z repozytorium projektu.
3. Zgódź się na zmiany w systemie (instalator potrzebuje uprawnień administratora, bo zapisuje do `Program Files`).
4. Wybierz składniki. Domyślnie instalowane jest wszystko:

| Składnik | Gdzie trafia |
| --- | --- |
| Wtyczka VST3 | `C:\Program Files\Common Files\VST3\SPACE REVERB.vst3` (standardowy katalog VST3) |
| Program samodzielny | `C:\Program Files\SPACE\SPACE REVERB\SPACE REVERB.exe` + skrót w menu Start |
| Biblioteka (materiały, presety i przykładowe sceny do wglądu; wtyczka ma je wbudowane) | `C:\ProgramData\SPACE\SPACE REVERB\Biblioteka` |
| Instrukcja użytkownika | katalog programu + skrót „Instrukcja SPACE REVERB” w menu Start |
| spacecli (dla zaawansowanych) | `C:\Program Files\SPACE\SPACE REVERB\narzedzia\spacecli.exe` |

5. Na końcu możesz od razu uruchomić program albo otworzyć tę instrukcję.

Nowszą wersję instaluje się tak samo, na starszą (bez wcześniejszego odinstalowania).

## Pierwsze uruchomienie w DAW

Większość programów DAW sama przeszukuje katalog `C:\Program Files\Common Files\VST3`. Jeśli SPACE REVERB nie pojawia się
na liście efektów, uruchom w DAW ponowne skanowanie wtyczek (np. w Cubase: *Studio → VST Plug-in Manager → odśwież*,
w Reaperze: *Options → Preferences → Plug-ins → VST → Re-scan*). Wtyczka jest w kategorii **Reverb**, producent **SPACE**.

## Odinstalowanie (Windows)

*Start → SPACE REVERB → Odinstaluj SPACE REVERB* albo *Ustawienia → Aplikacje → SPACE REVERB → Odinstaluj*.
Usuwane są wtyczka, program, biblioteka i instrukcja. Ustawienia zapisane w projektach DAW zostają w tych projektach, a Twoje własne presety w `%APPDATA%\SPACE\SPACE REVERB\Presety`.

## macOS (Apple Silicon i Intel)

Paczka `SPACE-REVERB-…-macOS-universal.dmg` (lub `.zip`) działa na **macOS 11 (Big Sur) i nowszych**, natywnie na procesorach Apple Silicon (M1–M4) oraz Intel.

1. Otwórz obraz `.dmg` (lub rozpakuj `.zip`).
2. **Instalacja bez hasła administratora:** kliknij prawym przyciskiem myszy na `zainstaluj.command` i wybierz **Otwórz**.
   - **Ostrzeżenie Gatekeeper.** Wtyczka nie ma płatnego certyfikatu Apple Developer ID, dlatego macOS może zablokować uruchomienie pliku pobranego z internetu. W takim przypadku wejdź w *Ustawienia systemowe → Prywatność i ochrona* i kliknij **Otwórz mimo to**, albo uruchom w Terminalu `sh "/Volumes/SPACE REVERB …/zainstaluj.command"`. Skrypt automatycznie zdejmuje flagę kwarantanny z zainstalowanych wtyczek i programu.
3. Po instalacji pliki trafiają do katalogów użytkownika:

| Składnik | Gdzie trafia |
| --- | --- |
| Wtyczka VST3 | `~/Library/Audio/Plug-Ins/VST3/SPACE REVERB.vst3` |
| Wtyczka Audio Unit (AU — Logic Pro, GarageBand) | `~/Library/Audio/Plug-Ins/Components/SPACE REVERB.component` |
| Program samodzielny (Standalone) | `~/Applications/SPACE REVERB.app` |
| Biblioteka i instrukcja użytkownika | `~/Library/Application Support/SPACE/SPACE REVERB/` |
| Twoje własne presety | `~/Library/Application Support/SPACE/SPACE REVERB/Presety` |

4. Uruchom ponownie DAW albo zleć ponowne skanowanie wtyczek. W Logic Pro / GarageBand, jeśli wtyczka AU nie pojawi się od razu, wyloguj się i zaloguj ponownie.
5. **Odinstalowanie:** uruchom `odinstaluj.command` (Twoje własne presety w `Presety` zostają nienaruszone).
