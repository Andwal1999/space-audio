#include "space/physics/Medium.h"
#include "space/physics/Air.h"
#include "space/physics/ShoeboxRoom.h"
#include "space/core/Constants.h"
#include <cmath>

namespace space {

double MediumProperties::amplitudeFactor(std::size_t band, double d) const {
    return std::pow(10.0, -attenuationDbPerM[band] * d / 20.0);
}

std::string toString(MediumType t) { return t == MediumType::Vacuum ? "vacuum" : "air"; }

bool mediumTypeFromString(const std::string& s, MediumType& out) {
    if (s == "air") { out = MediumType::Air; return true; }
    if (s == "vacuum") { out = MediumType::Vacuum; return true; }
    return false;
}

MediumProperties computeMedium(const MediumState& st) {
    MediumProperties m;
    if (st.type == MediumType::Vacuum) {
        // Exact case: no medium, no acoustic wave. Not "very low pressure".
        m.propagates = false;
        m.speedOfSound = {0.0, Confidence::Analytic};
        m.density = {0.0, Confidence::Analytic};
        m.characteristicImpedance = {0.0, Confidence::Analytic};
        m.attenuationConfidence.fill(Confidence::Analytic);
        m.notes.push_back("Vacuum: sound does not propagate as an acoustic wave. The simulated path is silent.");
        return m;
    }

    const double T = st.temperatureC + constants::kelvinOffset;
    const double p = st.pressurePa;
    const double rh = st.relativeHumidityPercent;

    // Validity ranges. ISO 9613-1 states ~+-10 % accuracy for -20..50 C, 10..100 % RH,
    // p < 200 kPa and 50 Hz..10 kHz. We additionally treat p < 50 kPa conservatively.
    const bool tOk = st.temperatureC >= -20.0 && st.temperatureC <= 50.0;
    const bool rhOk = rh >= 10.0 && rh <= 100.0;
    const bool pOk = p >= 50e3 && p <= 200e3;
    const bool hard = T <= 0.0 || p <= 0.0 || rh < 0.0 || rh > 100.0;

    if (hard) {
        m.propagates = false;
        m.notes.push_back("Invalid medium state (non-positive temperature/pressure or humidity outside 0..100 %).");
        m.speedOfSound = {0.0, Confidence::OutOfRange};
        m.density = {0.0, Confidence::OutOfRange};
        m.characteristicImpedance = {0.0, Confidence::OutOfRange};
        m.attenuationConfidence.fill(Confidence::OutOfRange);
        return m;
    }

    const double c = air::speedOfSound(T, p, rh);
    const double rho = air::density(T, p, rh);
    // Ideal-gas mixture: error well below 0.5 % in the stated range.
    const Confidence thermo = (tOk && pOk) ? Confidence::Analytic : Confidence::Estimated;
    m.speedOfSound = {c, thermo};
    m.density = {rho, thermo};
    m.characteristicImpedance = {rho * c, thermo};

    for (std::size_t b = 0; b < kNumBands; ++b) {
        const double f = bandCentreHz(b);
        m.attenuationDbPerM[b] = air::iso9613AttenuationDbPerM(f, T, p, rh);
        const bool fOk = f >= 50.0 && f <= 10000.0;
        m.attenuationConfidence[b] = (tOk && rhOk && pOk && fOk) ? Confidence::Standard : Confidence::Estimated;
    }
    if (!tOk) m.notes.push_back("Temperature outside ISO 9613-1 range (-20..50 C): air absorption is extrapolated.");
    if (!rhOk) m.notes.push_back("Relative humidity outside ISO 9613-1 range (10..100 %): air absorption is extrapolated.");
    if (!pOk) m.notes.push_back("Pressure outside 50..200 kPa: values are extrapolated.");
    m.notes.push_back("16 kHz band is above the 10 kHz limit of ISO 9613-1: its air absorption is extrapolated.");
    return m;
}

double ShoeboxRoom::surfaceArea(int s) const {
    switch (s / 2) {
        case 0: return size.y * size.z;
        case 1: return size.x * size.z;
        default: return size.x * size.y;
    }
}

double ShoeboxRoom::totalSurfaceArea() const {
    double a = 0;
    for (int s = 0; s < 6; ++s) a += surfaceArea(s);
    return a;
}

bool ShoeboxRoom::contains(const Vec3& p, double m) const {
    return p.x > m && p.y > m && p.z > m && p.x < size.x - m && p.y < size.y - m && p.z < size.z - m;
}

double ShoeboxRoom::meanAbsorption(std::size_t b) const {
    double num = 0;
    for (int s = 0; s < 6; ++s) num += surfaceArea(s) * surfaces[s].absorption[b];
    return num / totalSurfaceArea();
}

} // namespace space
