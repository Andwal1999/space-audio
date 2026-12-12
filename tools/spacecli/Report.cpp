#include "Report.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/Modes.h"
#include "space/materials/Resolve.h"
#include <cmath>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <sstream>

using namespace space;

namespace spacecli {

namespace {
std::string fmt(double v, int prec = 2) {
    if (!std::isfinite(v)) return "–";
    std::ostringstream s; s << std::fixed << std::setprecision(prec) << v; return s.str();
}
const char* pl(Confidence c) {
    switch (c) {
        case Confidence::Analytic: return "analityczne";
        case Confidence::Standard: return "norma ISO";
        case Confidence::Computed: return "obliczone z modelu";
        case Confidence::Estimated: return "szacowane";
        case Confidence::OutOfRange: return "poza zakresem modelu";
    }
    return "?";
}
std::string translate(const std::string& en) {
    static const std::pair<const char*, const char*> table[] = {
        {"16 kHz band is above", "Pasmo 16 kHz leży powyżej granicy 10 kHz normy ISO 9613-1: tłumienie powietrza jest tam ekstrapolowane."},
        {"Temperature outside", "Temperatura poza zakresem ISO 9613-1 (-20..50 °C): tłumienie powietrza jest ekstrapolowane."},
        {"Relative humidity outside", "Wilgotność poza zakresem ISO 9613-1 (10..100 %): tłumienie powietrza jest ekstrapolowane."},
        {"Pressure outside", "Ciśnienie poza zakresem 50..200 kPa: wartości są ekstrapolowane."},
        {"Vacuum:", "Próżnia: dźwięk nie rozchodzi się jako fala akustyczna. Tor symulowany jest ciszą."},
        {"Absorption tables are measured", "Tabele pochłaniania zmierzono w powietrzu; dla tego ośrodka przeliczono je przez równoważną impedancję ściany (szacunek)."},
        {"Porous-layer model (Miki) used outside", "Model warstwy porowatej (Miki) użyty poza zakresem dopasowania w części pasm; wartości są tam mniej pewne."},
        {"Porous-layer model was fitted in air", "Model warstwy porowatej dopasowano w powietrzu; w innych gazach to szacunek."},
        {"Receiver '", "Mikrofon jest bliżej ściany niż promień detektora: energia późnego pogłosu przy nim jest mniej dokładna."},
    };
    for (const auto& [key, pl] : table) if (en.rfind(key, 0) == 0) return pl;
    return en;
}

} // namespace

std::string reportMarkdown(const SceneDesc& sc, const SimulationResult& r) {
    std::ostringstream o;
    const auto& m = r.medium;
    o << "# Raport symulacji: " << sc.name << "\n\n";
    o << "Pomieszczenie " << fmt(sc.room.size.x) << " × " << fmt(sc.room.size.y) << " × " << fmt(sc.room.size.z)
      << " m, kubatura " << fmt(sc.room.volume(), 1) << " m³, powierzchnia " << fmt(sc.room.totalSurfaceArea(), 1) << " m².\n\n";
    if (r.silent) {
        o << "**Ośrodek: próżnia. Dźwięk nie rozchodzi się jako fala akustyczna, odpowiedź impulsowa jest ciszą.**\n";
        return o.str();
    }
    o << "## Ośrodek\n\n| Wielkość | Wartość | Wiarygodność |\n| --- | --- | --- |\n";
    o << "| Prędkość dźwięku | " << fmt(m.speedOfSound.value, 2) << " m/s | " << pl(m.speedOfSound.confidence) << " |\n";
    o << "| Gęstość | " << fmt(m.density.value, 4) << " kg/m³ | " << pl(m.density.confidence) << " |\n";
    o << "| Impedancja ρc | " << fmt(m.characteristicImpedance.value, 1) << " Pa·s/m | " << pl(m.characteristicImpedance.confidence) << " |\n";
    o << "| Wykładnik adiabaty γ | " << fmt(m.heatCapacityRatio.value, 4) << " | " << pl(m.heatCapacityRatio.confidence) << " |\n";
    o << "| Ciepło właściwe c_p | " << fmt(m.specificHeatCp.value, 1) << " J/(kg·K) | " << pl(m.specificHeatCp.confidence) << " |\n";
    o << "| Lepkość | " << fmt(m.viscosity.value * 1e6, 2) << " µPa·s | " << pl(m.viscosity.confidence) << " |\n";
    o << "| Przewodność cieplna | " << fmt(m.thermalConductivity.value * 1e3, 2) << " mW/(m·K) | " << pl(m.thermalConductivity.confidence) << " |\n\n";
    o << "Skład (ułamki molowe, z parą wodną):";
    for (const auto& c : m.composition) o << " " << gas::id(c.gas) << " " << fmt(c.fraction * 100.0, 3) << " %;";
    o << "\n\n";
    if (!m.relaxations.empty()) {
        o << "Procesy relaksacji molekularnej: ";
        for (const auto& r : m.relaxations) o << r.name << " (f_r = " << fmt(r.frequencyHz, 0) << " Hz, siła " << fmt(r.strength, 5) << "); ";
        o << "\n\n";
    }
    o << "Temperatura " << fmt(sc.medium.temperatureC, 1) << " °C, ciśnienie " << fmt(sc.medium.pressurePa / 1000.0, 3)
      << " kPa, wilgotność " << fmt(sc.medium.relativeHumidityPercent, 0) << " %.\n\n";

    o << "## Materiały (współczynnik pochłaniania w polu rozproszonym, dla tego ośrodka)\n\n"
         "| Powierzchnia | Materiał | 63 | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k | Rozpraszanie 1k |\n"
         "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
    static const char* surfacePl[6] = {"ściana x=0", "ściana x=L", "ściana y=0", "ściana y=W", "podłoga", "sufit"};
    for (int k = 0; k < 6; ++k) {
        const auto& s = r.room.surfaces[k];
        const auto& def = sc.materials[k];
        o << "| " << surfacePl[k] << " | " << (def ? def->namePl : s.name + " (współczynniki podane wprost)") << " |";
        for (std::size_t b = 0; b < kNumBands; ++b) o << " " << fmt(s.absorption[b]) << " |";
        o << " " << fmt(s.scattering[4]) << " |\n";
    }
    o << "\nŹródła danych materiałów: docs/materials.md. Pasma 63 Hz i 16 kHz są ekstrapolowane (szacunek).\n\n";

    o << "## Czasy pogłosu (pasma oktawowe)\n\nT30, T20 i EDT policzone z symulowanej odpowiedzi impulsowej (obliczone z modelu, nie pomiar); „–” = pasmo praktycznie wygaszone przez ośrodek, czasu nie da się zmierzyć. "
         "Sabine i Eyring to klasyczne wzory dla pola rozproszonego, podane do porównania.\n\n";
    o << "| Pasmo [Hz] | Tłumienie w ośrodku [dB/km] | Sabine [s] | Eyring [s] |";
    for (const auto& rr : r.receivers) o << " T30 " << rr.name << " [s] | EDT " << rr.name << " [s] |";
    o << "\n| --- | --- | --- | --- |";
    for (std::size_t i = 0; i < r.receivers.size(); ++i) o << " --- | --- |";
    o << "\n";
    std::vector<std::array<DecayParameters, kNumBands>> dec;
    for (const auto& rr : r.receivers) dec.push_back(analyseDecay(rr.ir, sc.sampleRate));
    for (std::size_t b = 0; b < kNumBands; ++b) {
        o << "| " << kBandNames[b] << " | " << fmt(m.attenuationDbPerM[b] * 1000.0, 2)
          << (m.attenuationConfidence[b] == Confidence::Standard ? "" : " (szac.)")
          << " | " << fmt(sabineT60(r.room, m, b)) << " | " << fmt(eyringT60(r.room, m, b)) << " |";
        for (const auto& d : dec) o << " " << fmt(d[b].t30S) << " | " << fmt(d[b].edtS) << " |";
        o << "\n";
    }

    double t60mid = 0.5 * (eyringT60(r.room, m, 3) + eyringT60(r.room, m, 4));
    const double fS = schroederFrequency(t60mid, sc.room.volume());
    const auto modes = shoeboxModes(sc.room, m.speedOfSound.value, fS);
    o << "\n## Mody własne (analitycznie, ściany sztywne)\n\nCzęstotliwość Schroedera ≈ " << fmt(fS, 0)
      << " Hz (z Eyringa 500 Hz–1 kHz). Poniżej niej jest " << modes.size() << " modów. Pierwsze:\n\n";
    o << "| (nx, ny, nz) | f [Hz] | Rodzaj |\n| --- | --- | --- |\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(modes.size(), 12); ++i)
        o << "| (" << modes[i].nx << ", " << modes[i].ny << ", " << modes[i].nz << ") | " << fmt(modes[i].frequencyHz, 1)
          << " | " << toString(modes[i].kind) << " |\n";
    o << "\nW etapie 2 mody służą do analizy. Do dźwięku trafią w etapie 5 (model hybrydowy). "
         "Poniżej częstotliwości Schroedera model geometryczny (źródła pozorne + ray tracing) jest tylko przybliżeniem, "
         "dlatego wartości T30 i EDT w pasmach 63–125 Hz małych pomieszczeń należy traktować ostrożnie.\n";

    o << "\n## Pierwsze odbicia (" << r.receivers[0].name << ")\n\n| Rząd | Czas [ms] | Droga [m] | Poziom 1 kHz [dB] |\n| --- | --- | --- | --- |\n";
    const auto& arr = r.receivers[0].arrivals;
    for (std::size_t i = 0; i < std::min<std::size_t>(arr.size(), 10); ++i)
        o << "| " << arr[i].order << " | " << fmt(arr[i].timeS * 1000.0, 2) << " | " << fmt(arr[i].distanceM, 3)
          << " | " << fmt(20.0 * std::log10(arr[i].amplitude[4]), 1) << " |\n";

    o << "\n## Symulacja\n\nŹródła pozorne do rzędu " << sc.simulation.imageSourceOrder << ", "
      << sc.simulation.rayCount << " promieni, promień detektora " << fmt(r.rayStats.receiverRadiusM, 2) << " m, "
      << r.rayStats.reflections << " odbić, długość IR " << fmt(r.lengthS, 2) << " s, czas obliczeń " << fmt(r.elapsedS, 2) << " s.\n";
    if (!r.warnings.empty()) {
        o << "\n## Uwagi\n\n";
        for (const auto& w : r.warnings) o << "- " << translate(w) << "\n";
    }
    return o.str();
}

std::string reportJson(const SceneDesc& sc, const SimulationResult& r) {
    nlohmann::json j;
    j["scene"] = nlohmann::json::parse(sceneToJson(sc));
    j["silent"] = r.silent;
    j["medium"] = {{"speedOfSound", r.medium.speedOfSound.value}, {"density", r.medium.density.value},
                   {"impedance", r.medium.characteristicImpedance.value},
                   {"attenuationDbPerM", std::vector<double>(r.medium.attenuationDbPerM.begin(), r.medium.attenuationDbPerM.end())}};
    nlohmann::json rec = nlohmann::json::array();
    for (const auto& rr : r.receivers) {
        nlohmann::json x;
        x["name"] = rr.name;
        if (!r.silent) {
            const auto d = analyseDecay(rr.ir, sc.sampleRate);
            std::vector<double> t30, t20, edt;
            for (const auto& p : d) { t30.push_back(p.t30S); t20.push_back(p.t20S); edt.push_back(p.edtS); }
            x["t30"] = t30; x["t20"] = t20; x["edt"] = edt;
        }
        rec.push_back(x);
    }
    j["receivers"] = rec;
    if (!r.silent) {
        std::vector<double> sab, eyr;
        for (std::size_t b = 0; b < kNumBands; ++b) { sab.push_back(sabineT60(r.room, r.medium, b)); eyr.push_back(eyringT60(r.room, r.medium, b)); }
        j["sabine"] = sab; j["eyring"] = eyr;
    }
    j["elapsedS"] = r.elapsedS;
    j["warnings"] = r.warnings;
    return j.dump(2);
}

} // namespace spacecli
