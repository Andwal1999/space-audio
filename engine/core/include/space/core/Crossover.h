#pragma once
#include "space/core/Constants.h"
#include <cmath>

namespace space {

/**
 * Zero-phase, amplitude-complementary two-way crossover on a log-frequency axis:
 * low(f) + high(f) = 1 at every frequency, so a signal split into both parts and summed again is
 * reconstructed exactly. The transition is a cos^2 slope `widthOctaves` wide, centred on `frequencyHz`.
 *
 * Used by the hybrid model: the wave (modal) model is low-passed, the geometric model high-passed.
 * Where both models describe the same coherent sound (direct sound, early reflections) the parts add
 * back to the original. For mutually incoherent parts (the two late tails are independent random
 * realisations) the expected energy in the transition is low^2 + high^2, between 0.5 (-3 dB) at the
 * centre and 1 at the edges; averaged over a 0.5-octave transition this is -1.25 dB within that half
 * octave only (see docs/adr/0006-hybrid-modal-geometric.md).
 */
struct Crossover {
    double frequencyHz = 100.0;
    double widthOctaves = 0.5;

    double low(double f) const {
        if (f <= 0.0) return 1.0;
        const double x = std::log2(f / frequencyHz);
        const double h = 0.5 * widthOctaves;
        if (x <= -h) return 1.0;
        if (x >= h) return 0.0;
        const double c = std::cos(0.5 * constants::pi * (x + h) / widthOctaves);
        return c * c;
    }
    double high(double f) const { return 1.0 - low(f); }
    /** Highest frequency where low() is non-zero. */
    double lowPassEdgeHz() const { return frequencyHz * std::exp2(0.5 * widthOctaves); }
};

} // namespace space
