# ADR 0007: Tryb FIZYCZNY / KREATYWNY

Data: 2026-12-12. Stan: przyjęta.

## Kontekst

Specyfikacja (sekcja 8) wymaga dwóch trybów: FIZYCZNEGO, w którym nic nie zmienia fizycznego wyniku, oraz KREATYWNEGO,
w którym użytkownik świadomie łamie fizykę (ekstremalne skalowanie, nierealne materiały i pochłanianie, przesadne
wydłużanie pogłosu, gęstość odbić, zamrażanie i rozciąganie odpowiedzi impulsowej, nierealne parametry ośrodka).
Parametry fizyczne i kreatywne mają być wyraźnie oznaczone, a każdy musi realnie zmieniać dźwięk.

## Decyzja

- `space::CreativeSettings` (`engine/acoustics/Creative.h`) jest częścią `SceneDesc` (JSON: blok `creative`).
  Bez `enabled` (tryb FIZYCZNY) żadna wartość nie jest używana; test sprawdza, że IR jest wtedy identyczna bit w bit.
  Wartości domyślne są neutralne, więc samo przełączenie trybu nie zmienia dźwięku (też test).
- Każde ustawienie zmienia **wejście tego samego silnika**, nie dokłada efektu na wyjściu. Dzięki temu źródła pozorne,
  ray tracing, mody, widok 3D i wykres zaniku pozostają spójne:

| Ustawienie | Co zmienia w silniku | Zakres |
| --- | --- | --- |
| Skala przestrzeni | wymiary sali i położenia źródła i słuchacza ×k (para mikrofonów zachowuje rozstaw) | 0,1–10× |
| Wydłużenie pogłosu | każda strata działa k razy słabiej: α' = 1 − (1 − α)^(1/k), m' = m/k; w polu rozproszonym T60 × k dokładnie, barwa zaniku zachowana | 0,25–8× |
| Pochłanianie ścian | α × k (ograniczone do 0..1), także w modelu zależności od kąta | 0–4× |
| Barwa pochłaniania | α_b × 4^(t·(b − 4)/4): ±4× na skrajach pasma | −1..1 |
| Gęstość odbić | gęstość odbić w syntezie ogona 4πc³t²/V × k; dla k < 1 także jej sufit, ogon staje się rzadki | 0,01–10× |
| Prędkość dźwięku | tylko c × k (bez zmiany gazu) | 0,1–5× |
| Pochłanianie w ośrodku | tłumienie gazu × k (pasma i `attenuationDbPerMAt`) | 0–50× |
| Rozciągnięcie IR | rozciągnięcie gotowej IR w czasie, interpolacja sinc z oknem Hanna, filtr antyaliasingowy dla k < 1, energia zachowana | 0,25–4× |
| Zamrożenie ogona | histogram energii od chwili zamrożenia trzyma poziom i barwę do 12 s, potem wygaszenie 2 s | moment 20–2000 ms |

- Zamrożenie wyłącza model falowy (mody zanikałyby pod zamrożonym ogonem); ogon we wszystkich pasmach daje model
  geometryczny.
- W bardzo dużych salach (skala kreatywna) mody poniżej podziału są tak gęste, że pole jest tam rozproszone: gdy liczba
  par (mod, częstotliwość) przekracza 2·10⁸, model falowy jest pomijany z uwagą w interfejsie. Dotyczy to tylko sal
  większych niż fizyczny zakres parametrów (maks. 50 × 40 × 25 m nie przekracza progu).
- Wtyczka: parametr `mode` (Fizyczny/Kreatywny, automatyzowalny) i dziesięć parametrów `creative_*`. W trybie FIZYCZNYM
  zmiana parametru kreatywnego nie uruchamia symulacji. Interfejs: przełącznik TRYB w pasku presetów, zakładka KREATYWNY,
  kolorowe oznaczenia (zielony = fizyczne, różowy = kreatywne), w trybie FIZYCZNYM kontrolki kreatywne są przygaszone
  z wyjaśnieniem, a pasek stanu pokazuje „KREATYWNY: wynik niefizyczny”, gdy wynik nie jest fizyczny.

## Czego nie ma (jeszcze)

- Modulacji geometrii w czasie (wymaga ciągłej resymulacji albo interpolacji między IR, osobny etap).
- Prawdziwego nieskończonego zamrożenia (zamrożony ogon trwa 12 s, bo splot ma skończoną IR).
- Przy skali prędkości dźwięku część relaksacyjna tłumienia gazów innych niż powietrze liczona jest dla nowego c
  (drobna zmiana, tylko w trybie kreatywnym).
