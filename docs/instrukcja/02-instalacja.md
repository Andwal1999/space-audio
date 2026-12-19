# Instalacja i odinstalowanie

SPACE REVERB działa na **Windows** (x64), **macOS** (Apple Silicon i Intel, macOS 11 lub nowszy) i **Linuksie** (x64).

## Instalacja (Windows)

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

## Pierwsze uruchomienie w DAW (Windows)

Większość programów DAW sama przeszukuje katalog `C:\Program Files\Common Files\VST3`. Jeśli SPACE REVERB nie pojawia się
na liście efektów, uruchom w DAW ponowne skanowanie wtyczek (np. w Cubase: *Studio → VST Plug-in Manager → odśwież*,
w Reaperze: *Options → Preferences → Plug-ins → VST → Re-scan*). Wtyczka jest w kategorii **Reverb**, producent **SPACE**.

## Odinstalowanie (Windows)

*Start → SPACE REVERB → Odinstaluj SPACE REVERB* albo *Ustawienia → Aplikacje → SPACE REVERB → Odinstaluj*.
Usuwane są wtyczka, program, biblioteka i instrukcja. Ustawienia zapisane w projektach DAW zostają w tych projektach, a Twoje własne presety w `%APPDATA%\SPACE\SPACE REVERB\Presety`.


## Instalacja (macOS)

1. Uruchom plik `SPACE-REVERB-…-macos.pkg`. Jeden instalator działa na Macach z procesorem Apple (M1 i nowsze) i Intel.
2. **Blokada Gatekeeper.** Instalator nie jest podpisany certyfikatem Apple, więc macOS najpierw go zablokuje.
   Kliknij **Gotowe**, otwórz *Ustawienia systemowe → Prywatność i ochrona*, przewiń do sekcji *Ochrona* i kliknij
   **Otwórz mimo to** przy pliku SPACE REVERB, potem potwierdź hasłem. Na macOS 13 i starszych wystarczy też kliknąć plik
   prawym przyciskiem i wybrać *Otwórz*.
3. Przejdź przez instalator. Trafiają:

| Składnik | Gdzie trafia |
| --- | --- |
| Wtyczka VST3 | `/Library/Audio/Plug-Ins/VST3/SPACE REVERB.vst3` |
| Wtyczka Audio Unit (Logic, GarageBand) | `/Library/Audio/Plug-Ins/Components/SPACE REVERB.component` |
| Program samodzielny | `/Applications/SPACE REVERB.app` |
| Biblioteka i instrukcja | `/Library/Application Support/SPACE/SPACE REVERB` |

W Logic Pro, jeśli wtyczki nie ma na liście: *Logic Pro → Ustawienia → Plug-in Manager → Reset & Rescan Selection*.
Program samodzielny przy pierwszym uruchomieniu pyta o dostęp do mikrofonu: zezwól, inaczej nie dostanie dźwięku z wejścia.
Twoje presety są w `~/Library/SPACE/SPACE REVERB/Presety`. Odinstalowanie opisuje plik `INSTALACJA-macOS.txt` dołączony do instalatora.

## Instalacja (Linux)

Rozpakuj `SPACE-REVERB-…-linux-x64.tar.gz` i uruchom w rozpakowanym folderze `./zainstaluj.sh` (bez `sudo`). Wtyczka trafia do
`~/.vst3`, program do menu aplikacji (polecenie `space-reverb`). Wymagania (glibc 2.35+, np. Ubuntu 22.04+, Debian 12+,
Fedora 36+), lista bibliotek i odinstalowanie (`./odinstaluj.sh`) są w pliku `INSTALACJA.txt` w paczce.
Twoje presety są w `~/.config/SPACE/SPACE REVERB/Presety`.
