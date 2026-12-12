#include "space/acoustics/Analysis.h"
#include "space/core/BandFilterBank.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace space {

std::vector<double> energyDecayCurveDb(const std::vector<double>& x) {
    std::vector<double> edc(x.size());
    double acc = 0.0;
    for (std::size_t i = x.size(); i-- > 0;) { acc += x[i] * x[i]; edc[i] = acc; }
    const double total = acc > 0 ? acc : 1.0;
    for (auto& v : edc) v = 10.0 * std::log10(std::max(v / total, 1e-300));
    return edc;
}

namespace {
// Least-squares slope (dB/s) of the EDC between two levels; NaN if the range is not reached.
double slopeBetween(const std::vector<double>& edc, double fs, double hiDb, double loDb) {
    std::size_t i0 = edc.size(), i1 = edc.size();
    for (std::size_t i = 0; i < edc.size(); ++i) {
        if (i0 == edc.size() && edc[i] <= hiDb) i0 = i;
        if (edc[i] <= loDb) { i1 = i; break; }
    }
    if (i0 >= edc.size() || i1 >= edc.size() || i1 <= i0 + 1) return std::numeric_limits<double>::quiet_NaN();
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    const double n = static_cast<double>(i1 - i0 + 1);
    for (std::size_t i = i0; i <= i1; ++i) {
        const double t = static_cast<double>(i) / fs;
        sx += t; sy += edc[i]; sxx += t * t; sxy += t * edc[i];
    }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}
} // namespace

std::array<DecayParameters, kNumBands> analyseDecay(const std::vector<double>& ir, double fs) {
    std::array<DecayParameters, kNumBands> out{};
    const auto bands = BandFilterBank::split(ir, fs, BandFilterBank::kAnalysisTransition);
    // A band holding less than -60 dB of the strongest band's energy (e.g. 16 kHz in dry CO2, absorbed within
    // centimetres) contains only filter-bank leakage from other bands: its decay is not measurable.
    std::array<double, kNumBands> energy{};
    double maxEnergy = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        for (double v : bands[b]) energy[b] += v * v;
        maxEnergy = std::max(maxEnergy, energy[b]);
    }
    for (std::size_t b = 0; b < kNumBands; ++b) {
        if (!(energy[b] > 1e-6 * maxEnergy)) {
            const double nan = std::numeric_limits<double>::quiet_NaN();
            out[b].edtS = out[b].t20S = out[b].t30S = nan;
            continue;
        }
        const auto edc = energyDecayCurveDb(bands[b]);
        out[b].edtS = -60.0 / slopeBetween(edc, fs, 0.0, -10.0);
        out[b].t20S = -60.0 / slopeBetween(edc, fs, -5.0, -25.0);
        out[b].t30S = -60.0 / slopeBetween(edc, fs, -5.0, -35.0);
    }
    return out;
}

namespace {
constexpr double k24ln10 = 55.262042231857095; // 24 ln 10
}

double sabineT60(const ShoeboxRoom& room, const MediumProperties& m, std::size_t b) {
    double A = 0;
    for (int s = 0; s < 6; ++s) A += room.surfaceArea(s) * room.surfaces[s].absorption[b];
    const double V = room.volume();
    return k24ln10 * V / (m.speedOfSound.value * (A + 4.0 * m.energyAttenuationPerM(b) * V));
}

double eyringT60(const ShoeboxRoom& room, const MediumProperties& m, std::size_t b) {
    const double S = room.totalSurfaceArea();
    const double a = room.meanAbsorption(b);
    const double V = room.volume();
    const double A = a >= 1.0 ? 1e300 : -S * std::log(1.0 - a);
    return k24ln10 * V / (m.speedOfSound.value * (A + 4.0 * m.energyAttenuationPerM(b) * V));
}

double sabineT60(double V, const std::array<double, 6>& areas, const ShoeboxRoom& room, const MediumProperties& m, std::size_t b) {
    double A = 0;
    for (int s = 0; s < 6; ++s) A += areas[static_cast<std::size_t>(s)] * room.surfaces[static_cast<std::size_t>(s)].absorption[b];
    return k24ln10 * V / (m.speedOfSound.value * (A + 4.0 * m.energyAttenuationPerM(b) * V));
}

double eyringT60(double V, const std::array<double, 6>& areas, const ShoeboxRoom& room, const MediumProperties& m, std::size_t b) {
    double S = 0, A = 0;
    for (int s = 0; s < 6; ++s) {
        S += areas[static_cast<std::size_t>(s)];
        A += areas[static_cast<std::size_t>(s)] * room.surfaces[static_cast<std::size_t>(s)].absorption[b];
    }
    const double a = S > 0 ? A / S : 0.0;
    const double Ae = a >= 1.0 ? 1e300 : -S * std::log(1.0 - a);
    return k24ln10 * V / (m.speedOfSound.value * (Ae + 4.0 * m.energyAttenuationPerM(b) * V));
}

} // namespace space
