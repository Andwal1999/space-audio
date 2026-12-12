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
const char* modeKindPl(ModeKind k) {
    switch (k) {
        case ModeKind::Axial: return "osiowy";
        case ModeKind::Tangential: return "styczny";
        case ModeKind::Oblique: return "ukośny";
    }
    return "?";
}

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

std::array<double, 6> slotAreas(const SimulationResult& r) {
    if (r.mesh) return r.mesh->slotAreas();
    std::array<double, 6> a{};
    for (int k = 0; k < 6; ++k) a[static_cast<std::size_t>(k)] = r.room.surfaceArea(k);
    return a;
}

const char* shapePl(geometry::ShapeKind k) {
    switch (k) {
    case geometry::ShapeKind::Box: return "prostopadłościan";
    case geometry::ShapeKind::Cube: return "sześcian";
    case geometry::ShapeKind::Irregular: return "nieregularny (ściany nierównoległe)";
    case geometry::ShapeKind::RoundedBox: return "zaokrąglone narożniki";
    case geometry::ShapeKind::VaultedHall: return "sala ze sklepieniem";
    case geometry::ShapeKind::Tunnel: return "tunel";
    case geometry::ShapeKind::Cathedral: return "katedra (bazylika)";
    case geometry::ShapeKind::ConcertHall: return "sala koncertowa z balkonami";
    case geometry::ShapeKind::IndustrialHall: return "hala przemysłowa (dach szedowy)";
    case geometry::ShapeKind::Cylinder: return "walec";
    case geometry::ShapeKind::Dome: return "kopuła";
    case geometry::ShapeKind::Ellipsoid: return "elipsoida";
    case geometry::ShapeKind::Sphere: return "kula";
    }
    return "?";
}

} // namespace

std::string reportMarkdown(const SceneDesc& sc, const SimulationResult& r) {
    std::ostringstream o;
    const auto& m = r.medium;
    o << "# Raport symulacji: " << sc.name << "\n\n";
    const auto areas = slotAreas(r);
    o << "Pomieszczenie: " << shapePl(sc.shape.kind) << ", " << fmt(r.room.size.x) << " × " << fmt(r.room.size.y) << " × " << fmt(r.room.size.z)
      << " m, kubatura " << fmt(r.volume, 1) << " m³, powierzchnia " << fmt(r.surfaceArea, 1) << " m²";
    if (r.mesh) o << " (siatka: " << r.mesh->triangles.size() << " trójkątów)";
    o << ".\n\n";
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
          << " | " << fmt(sabineT60(r.volume, areas, r.room, m, b)) << " | " << fmt(eyringT60(r.volume, areas, r.room, m, b)) << " |";
        for (const auto& d : dec) o << " " << fmt(d[b].t30S) << " | " << fmt(d[b].edtS) << " |";
        o << "\n";
    }

    double t60mid = 0.5 * (eyringT60(r.volume, areas, r.room, m, 3) + eyringT60(r.volume, areas, r.room, m, 4));
    const double fS = schroederFrequency(t60mid, r.volume);
    if (r.crossoverHz > 0.0) {
        std::size_t below = 0;
        for (const auto& md : r.modes) if (md.mode.frequencyHz <= r.crossoverHz) ++below;
        o << "\n## Model falowy: mody własne (etap 5)\n\nPoniżej " << fmt(r.crossoverHz, 0)
          << " Hz dźwięk liczy model falowy: suma " << r.modes.size() << " modów pomieszczenia do " << fmt(r.maxModeHz, 0)
          << " Hz (" << below << " z nich poniżej częstotliwości podziału; wyższe dają tam swoją odpowiedź poza rezonansem). "
          << "Powyżej działa model geometryczny (źródła pozorne + ray tracing). Przejście: zerofazowy podział cos² o szerokości 0,5 oktawy, "
          << "części sumują się dokładnie do 1. Częstotliwość Schroedera ≈ " << fmt(fS, 0) << " Hz (z Eyringa 500 Hz–1 kHz).\n\n"
          << "Częstotliwości i kształty modów: rozwiązanie analityczne dla ścian sztywnych. Tłumienie każdego modu: ściany "
          << "(pochłanianie materiału dla tego ośrodka, mod osiowy i styczny tłumiony słabiej niż ukośny) i ośrodek. "
          << "Dla silnie pochłaniających powierzchni (α > 0,3) tłumienie jest szacunkiem.";
        if (r.modesApproximate)
            o << "\n\n**Uwaga: ten kształt nie jest prostopadłościanem. Mody są PRZYBLIŻONE równoważnym prostopadłościanem o tej samej "
                 "kubaturze i proporcjach (zgadza się gęstość modów i ich tłumienie, nie dokładne częstotliwości i kształty modów tej bryły).**";
        o << " Pierwsze mody:\n\n";
        o << "| (nx, ny, nz) | f [Hz] | Rodzaj | T60 modu [s] |\n| --- | --- | --- | --- |\n";
        for (std::size_t i = 0; i < std::min<std::size_t>(r.modes.size(), 12); ++i) {
            const auto& md = r.modes[i];
            o << "| (" << md.mode.nx << ", " << md.mode.ny << ", " << md.mode.nz << ") | " << fmt(md.mode.frequencyHz, 1)
              << " | " << modeKindPl(md.mode.kind) << " | " << fmt(md.t60S(), 2) << " |\n";
        }
    } else {
        const auto modes = shoeboxModes(sc.room, m.speedOfSound.value, fS);
        o << "\n## Mody własne (analitycznie, ściany sztywne)\n\nModel falowy wyłączony (waveModel = false): cały dźwięk liczy model "
             "geometryczny. Częstotliwość Schroedera ≈ " << fmt(fS, 0) << " Hz, poniżej niej jest " << modes.size()
          << " modów; tam model geometryczny jest tylko przybliżeniem.\n\n";
        o << "| (nx, ny, nz) | f [Hz] | Rodzaj |\n| --- | --- | --- |\n";
        for (std::size_t i = 0; i < std::min<std::size_t>(modes.size(), 12); ++i)
            o << "| (" << modes[i].nx << ", " << modes[i].ny << ", " << modes[i].nz << ") | " << fmt(modes[i].frequencyHz, 1)
              << " | " << modeKindPl(modes[i].kind) << " |\n";
    }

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
        const auto areas = slotAreas(r);
        for (std::size_t b = 0; b < kNumBands; ++b) {
            sab.push_back(sabineT60(r.volume, areas, r.room, r.medium, b));
            eyr.push_back(eyringT60(r.volume, areas, r.room, r.medium, b));
        }
        j["sabine"] = sab; j["eyring"] = eyr;
    }
    j["elapsedS"] = r.elapsedS;
    j["room"] = {{"shape", geometry::toString(sc.shape.kind)}, {"volume", r.volume}, {"surfaceArea", r.surfaceArea},
                 {"triangles", r.mesh ? r.mesh->triangles.size() : 0}, {"modesApproximate", r.modesApproximate}};
    j["waveModel"] = {{"crossoverHz", r.crossoverHz}, {"maxModeHz", r.maxModeHz}, {"modeCount", r.modes.size()}};
    j["warnings"] = r.warnings;
    return j.dump(2);
}

} // namespace spacecli
