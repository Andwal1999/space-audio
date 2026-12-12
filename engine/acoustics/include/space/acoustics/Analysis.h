#pragma once
#include "space/core/Bands.h"
#include "space/physics/Medium.h"
#include "space/physics/ShoeboxRoom.h"
#include <vector>

namespace space {

/** Decay parameters for one band, from Schroeder backward integration. NaN when not measurable. */
struct DecayParameters {
    double edtS = 0;  ///< early decay time (0..-10 dB) x 6
    double t20S = 0;  ///< -5..-25 dB x 3
    double t30S = 0;  ///< -5..-35 dB x 2
};

/** Energy decay curve in dB (0 dB at t=0) of a signal. */
std::vector<double> energyDecayCurveDb(const std::vector<double>& x);

/** EDT/T20/T30 per octave band of an impulse response. These are computed from the model, not measured. */
std::array<DecayParameters, kNumBands> analyseDecay(const std::vector<double>& ir, double sampleRate);

/** Classical diffuse-field estimates including air absorption. */
double sabineT60(const ShoeboxRoom& room, const MediumProperties& m, std::size_t band);
double eyringT60(const ShoeboxRoom& room, const MediumProperties& m, std::size_t band);
/** Same estimates for any room shape: volume and the area of each material slot (stage 6). */
double sabineT60(double volume, const std::array<double, 6>& slotAreas, const ShoeboxRoom& slots, const MediumProperties& m, std::size_t band);
double eyringT60(double volume, const std::array<double, 6>& slotAreas, const ShoeboxRoom& slots, const MediumProperties& m, std::size_t band);

} // namespace space
