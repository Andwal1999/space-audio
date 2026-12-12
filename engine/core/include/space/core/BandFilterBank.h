#pragma once
#include "space/core/Bands.h"
#include <array>
#include <vector>

namespace space {

/**
 * Zero-phase octave filter bank built from complementary cos^2 crossovers on a log-frequency axis.
 * Each band is flat inside its octave and crosses over to its neighbour with a cos^2 slope that is
 * `transitionOctaves` wide, centred on the band edge (fc * 2^(+-1/2)).
 * The nine band masks sum to exactly 1 at every frequency, so splitting a signal and summing
 * the bands reconstructs it perfectly (up to floating-point rounding).
 * Offline only: works on whole signals via one FFT.
 */
class BandFilterBank {
public:
    /** Gain of band b's mask at frequency f (Hz). */
    static double maskGain(std::size_t b, double f, double transitionOctaves = kSynthesisTransition);

    /** Split x into kNumBands zero-phase band signals of the same length as x. */
    static std::array<std::vector<double>, kNumBands> split(const std::vector<double>& x, double sampleRate,
                                                             double transitionOctaves = kSynthesisTransition);

    /** Filter x with a single band mask. */
    static std::vector<double> filterBand(const std::vector<double>& x, std::size_t b, double sampleRate,
                                          double transitionOctaves = kSynthesisTransition);

    /** Fraction of white-noise energy passed by band b at the given sample rate. */
    static double whiteNoiseEnergyFraction(std::size_t b, double sampleRate, double transitionOctaves = kSynthesisTransition);

    /**
     * Sum of band-weighted signals: y = sum_b filterBand(x_b, b). Uses one forward FFT per band and a
     * single inverse FFT (the masks are applied and summed in the frequency domain).
     */
    static std::vector<double> combineBands(const std::array<std::vector<double>, kNumBands>& perBand, double sampleRate,
                                            double transitionOctaves = kSynthesisTransition);

    /** Crossover width used to build IRs: smooth spectral interpolation between bands, short ringing. */
    static constexpr double kSynthesisTransition = 0.5;
    /** Crossover width used for analysis (closer to IEC 61260 octave filters). */
    static constexpr double kAnalysisTransition = 0.2;
};

} // namespace space
