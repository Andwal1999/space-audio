#pragma once
#include "space/acoustics/RayTracer.h"
#include <cstdint>
#include <vector>

namespace space {

/**
 * Turns an energy histogram into a pressure signal. A Poisson-distributed sequence of +-1 impulses
 * whose density grows like 4 pi c^3 t^2 / V (as reflections do in a real room) is split into octave
 * bands, and each band is shaped so that its energy per bin matches the histogram.
 */
std::vector<double> synthesizeLate(const EnergyHistogram& hist, double sampleRate, std::size_t length,
                                   double volume, double speedOfSound, std::uint64_t seed,
                                   double maxDensityPerS = 20000.0);

} // namespace space
