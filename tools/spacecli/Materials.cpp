#include "Materials.h"
#include "space/materials/MaterialLibrary.h"
#include "space/materials/Resolve.h"
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

using namespace space;
using namespace space::materials;

namespace spacecli {

namespace {
std::string fmt(double v) { std::ostringstream s; s << std::fixed << std::setprecision(2) << v; return s.str(); }
const char* mark(DataOrigin o) {
    switch (o) {
        case DataOrigin::Literature: return "";
        case DataOrigin::Extrapolated: return "ᵉ";
        case DataOrigin::Model: return "ᵐ";
        case DataOrigin::Estimate: return "ˢ";
    }
    return "";
}
} // namespace

std::string materialsMarkdown() {
    const auto& lib = MaterialLibrary::builtin();
    const MediumProperties air = computeMedium(referenceMedium());
    std::ostringstream o;
    o << "# Biblioteka materiałów SPACE\n\n"
         "Plik wygenerowany poleceniem `spacecli materials` z `data/materials/builtin.json`. Nie edytuj ręcznie.\n\n"
         "Wartości: współczynnik pochłaniania w polu rozproszonym (pasma oktawowe, Hz) w powietrzu 20 °C, 101,325 kPa, "
         "oraz współczynnik rozpraszania przy 1 kHz.\n\n"
         "Oznaczenia: bez znaku = dane z literatury, ᵉ = ekstrapolacja (powielenie najbliższego pasma), "
         "ᵐ = model fizyczny, ˢ = szacunek.\n\n"
         "## Jak silnik używa tych danych\n\n"
         "1. **Tabele z literatury** podają pochłanianie w polu rozproszonym, zmierzone w powietrzu. W każdym paśmie silnik dobiera "
         "równoważną rzeczywistą impedancję ściany Z, która daje dokładnie tę wartość (wzór Parisa dla ściany lokalnie reagującej). "
         "Z niej wynika zależność od kąta padania: ściana twarda pochłania najwięcej przy padaniu prawie stycznym (cos θ ≈ 1/ζ), a przy padaniu dokładnie stycznym odbija całkowicie. W innym gazie ta sama impedancja "
         "ściany jest porównywana z ρc nowego ośrodka (np. hel ma ok. 2,5 razy mniejsze ρc, więc twarde ściany odbijają jeszcze lepiej). "
         "To przybliżenie, oznaczone jako szacunek.\n"
         "2. **Materiały z modelu** (pianki, warstwy ze szczeliną) liczone są modelem Miki (1990) i przenoszeniem impedancji przez warstwy "
         "na sztywnej ścianie, dla rzeczywistych ρ i c ośrodka. Wynikiem jest zespolona impedancja, pochłanianie dla każdego kąta i w polu rozproszonym.\n"
         "3. **Rozpraszanie** bez danych z pomiaru liczone jest z szacowanej chropowatości h (wartość średniokwadratowa) modelem "
         "Kirchhoffa (Beckmann i Spizzichino 1963): s = 1 − (1 − e^−a)/a, a = (2kh)², plus minimum 0,05 dla dyfrakcji na krawędziach. "
         "Liczba falowa k zależy od prędkości dźwięku w ośrodku.\n\n"
         "Źródło tabel: M. Vorländer, *Auralization*, Springer 2008, dodatek A (pochłanianie) i B (rozpraszanie), "
         "w transkrypcji biblioteki pyroomacoustics (`pyroomacoustics/data/materials.json`, licencja MIT).\n\n";

    std::map<std::string, std::vector<const MaterialDefinition*>> byCat;
    std::vector<std::string> order;
    for (const auto& m : lib.all()) {
        if (!byCat.count(m.category)) order.push_back(m.category);
        byCat[m.category].push_back(&m);
    }
    for (const auto& cat : order) {
        o << "## " << cat << "\n\n| Materiał | id | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | s 1k |\n"
             "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (const auto* m : byCat[cat]) {
            ResolvedInfo info;
            const auto r = resolve(*m, air, &info);
            o << "| " << m->namePl << " | `" << m->id << "` |";
            for (std::size_t b = 0; b < kNumBands; ++b) o << " " << fmt(r.absorption[b]) << mark(info.absorptionOrigin[b]) << " |";
            o << " " << fmt(r.scattering[4]) << mark(info.scatteringOrigin[4]) << " |\n";
        }
        o << "\n";
        for (const auto* m : byCat[cat]) {
            o << "- **" << m->namePl << "** (" << m->nameEn << "). " << m->descriptionPl << "\n"
              << "  - Pochłanianie: " << m->absorptionSource << "\n"
              << "  - Rozpraszanie: " << m->scatteringSource << "\n";
        }
        o << "\n";
    }
    return o.str();
}

} // namespace spacecli
