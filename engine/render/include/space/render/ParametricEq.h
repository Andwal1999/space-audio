#pragma once
#include <array>
#include <cstddef>

namespace space::render {

/** Filter shapes of one equalizer band. The order is stable: plugin parameters store the index. */
enum class EqFilterType { Bell = 0, LowShelf, HighShelf, HighPass, LowPass, Notch };
inline constexpr int kNumEqFilterTypes = 6;

/** True for the shapes whose gain control means something (bell and shelves). */
constexpr bool eqTypeUsesGain(EqFilterType t) {
    return t == EqFilterType::Bell || t == EqFilterType::LowShelf || t == EqFilterType::HighShelf;
}
/** True for the shapes that can be cascaded to a steeper slope (high and low pass). */
constexpr bool eqTypeUsesSlope(EqFilterType t) { return t == EqFilterType::HighPass || t == EqFilterType::LowPass; }

/** Settings of one band as the user sets them. */
struct EqBandSettings {
    bool enabled = false;
    EqFilterType type = EqFilterType::Bell;
    double frequencyHz = 1000.0;
    double gainDb = 0.0;      ///< bell and shelves only
    double q = 0.707;         ///< bandwidth (bell, notch), resonance (pass filters), shelf steepness
    int slopeDbPerOct = 12;   ///< high / low pass: 12, 24, 36 or 48 dB per octave
};

/** Limits the equalizer clamps every value to (also used by the plugin parameter ranges). */
struct EqLimits {
    static constexpr double minFrequencyHz = 10.0;
    static constexpr double maxFrequencyHz = 22000.0;
    static constexpr double minGainDb = -24.0;
    static constexpr double maxGainDb = 24.0;
    static constexpr double minQ = 0.1;
    static constexpr double maxQ = 18.0;
};

/**
 * Magnitude response in dB of one band at frequency f, exactly as ParametricEq renders it once
 * the band has settled (same coefficients, evaluated on the unit circle). 0 dB for a disabled band.
 * Used by the editor to draw the curve, and by the tests to check the audio path against it.
 */
double eqBandMagnitudeDb(const EqBandSettings& band, double frequencyHz, double sampleRate);

/**
 * Real-time parametric equalizer: up to kMaxBands bands for up to kMaxChannels channels, plus an
 * output gain. Every band is a cascade of state-variable filters (Simper's linear trapezoidal
 * SVF, double precision state): the response equals the bilinear transform of the analog
 * prototype (RBJ cookbook shapes) and stays stable and quiet while the coefficients move.
 *
 * Real-time safety: no allocation, no locks, no system calls after prepare(). setBand() and
 * setOutputGainDb() only store targets; process() glides frequency (log), gain (dB) and Q (log)
 * towards them (two-stage smoothing, ~40 ms to settle), recomputing coefficients every 4 samples
 * while gliding.
 *
 * Click-free switching: turning a band on or off, or changing its shape or slope, fades the band
 * between its input and its output (10 ms); a shape change fades out, swaps, fades in.
 *
 * Transparency: when no band is on (and none is fading) and the output gain is 0 dB, process()
 * leaves the samples untouched, bit for bit. A bell or shelf at 0 dB is also exact (x -> x).
 */
class ParametricEq {
public:
    static constexpr int kMaxBands = 8;
    static constexpr int kMaxChannels = 2;
    static constexpr int kMaxSections = 4;   // 48 dB/oct = 4 second-order sections

    void prepare(double sampleRate);
    /** Clears the filter state; settings jump to their targets (no glide). */
    void reset();

    void setBand(int index, const EqBandSettings& settings);
    void setOutputGainDb(double db);

    /** In-place processing of numChannels (<= kMaxChannels) channels of n samples. */
    void process(float* const* channels, int numChannels, int n);
    /** True when process() would leave the signal untouched. */
    bool isTransparent() const;

private:
    struct Coeffs { double a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0; };
    struct Band {
        EqBandSettings target;           // as last set
        EqFilterType type = EqFilterType::Bell;   // shape being rendered
        int sections = 1;                // being rendered
        double logF = 0, gain = 0, logQ = 0;      // current (gliding) values
        double midF = 0, midG = 0, midQ = 0;      // first smoothing stage
        bool gliding = false;
        double mix = 0, mixTarget = 0;   // 0 = bypassed, 1 = fully filtered
        std::array<Coeffs, kMaxSections> c{};
        std::array<std::array<std::array<double, 2>, kMaxSections>, kMaxChannels> s{};  // ic1eq, ic2eq
    };

    void updateCoefficients(Band& b) const;
    void glide(Band& b);
    static void snap(Band& b);
    void processBand(Band& b, float* const* ch, int numChannels, int start, int n);

    double fs = 48000.0;
    double glideCoef = 0.0;   // per coefficient update step
    double mixStep = 0.0;     // per sample
    std::array<Band, kMaxBands> bands{};
    double outGain = 1.0, outGainTarget = 1.0, outStep = 0.0;  // outStep: one-pole coefficient per sample
};

} // namespace space::render
