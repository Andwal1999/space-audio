#pragma once
#include "space/core/Bands.h"
#include "space/core/Confidence.h"
#include <string>
#include <vector>

namespace space {

/** Which gas fills the space. Stage 2 implements Air and Vacuum; other gases arrive in stage 4. */
enum class MediumType { Air, Vacuum };

/** User-facing thermodynamic state of the medium. */
struct MediumState {
    MediumType type = MediumType::Air;
    double temperatureC = 20.0;
    double pressurePa = 101325.0;
    double relativeHumidityPercent = 50.0; ///< used only for air
};

/** A value together with how much it can be trusted. */
struct Quantity {
    double value = 0.0;
    Confidence confidence = Confidence::Computed;
};

/** Everything the acoustic simulation needs to know about the medium. */
struct MediumProperties {
    bool propagates = true;          ///< false in vacuum: no acoustic propagation at all
    Quantity speedOfSound;           ///< m/s
    Quantity density;                ///< kg/m^3
    Quantity characteristicImpedance;///< rho*c, Pa s/m (rayl)
    /** Attenuation per band in dB/m (sound pressure level), at band centre frequency. */
    BandArray attenuationDbPerM{};
    std::array<Confidence, kNumBands> attenuationConfidence{};
    std::vector<std::string> notes;  ///< validity remarks shown to the user

    /** Energy attenuation coefficient m (1/m) so that E(d) = E0 * exp(-m d). */
    double energyAttenuationPerM(std::size_t band) const { return attenuationDbPerM[band] / 4.342944819032518; }
    /** Pressure-amplitude factor after travelling d metres. */
    double amplitudeFactor(std::size_t band, double distanceM) const;
};

/** Compute medium properties for the given state. Never throws; problems are reported in notes/confidence. */
MediumProperties computeMedium(const MediumState& state);

std::string toString(MediumType t);
bool mediumTypeFromString(const std::string& s, MediumType& out);

} // namespace space
