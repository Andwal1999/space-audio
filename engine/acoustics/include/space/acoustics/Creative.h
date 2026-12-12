#pragma once
#include "space/physics/Medium.h"
#include "space/physics/ShoeboxRoom.h"
#include <vector>

namespace space {

struct SceneDesc;
struct EnergyHistogram;

/**
 * CREATIVE mode (docs/adr/0007-creative-mode.md). Deliberate, clearly labelled departures from
 * physics. With enabled == false (PHYSICAL mode) none of these values is used and the simulation
 * is exactly the physical one. Every value at its neutral default also leaves the result
 * unchanged, so switching the mode alone never changes the sound.
 *
 * Each control changes a well-defined input of the physical engine (never a "reverb knob" added
 * on top), so the simulation stays self-consistent: early reflections, ray tracing, room modes
 * and the 3D view all see the same modified world.
 */
struct CreativeSettings {
    bool enabled = false;

    /** Uniform scale of the room, the source and listener positions (0.1..10; a microphone array keeps its size). 10 x a 50 m hall = 500 m. */
    double roomScale = 1.0;
    /**
     * Decay stretch (0.1..10): every energy loss (walls and medium) is applied 1/k times as
     * strongly, alpha' = 1 - (1 - alpha)^(1/k), m' = m / k, which multiplies the decay time by
     * exactly k in a diffuse field while keeping the colour of the decay.
     */
    double decayStretch = 1.0;
    /** Multiplier of every wall absorption coefficient (0..4; result clamped to 0..1). 0 = perfect mirrors. */
    double absorptionScale = 1.0;
    /** Spectral tilt of wall absorption (-1..1): alpha_b *= 4^(tilt * (b - 1 kHz band) / 4). +1 = walls swallow highs. */
    double absorptionTilt = 0.0;
    /** Multiplier of the reflection density of the diffuse tail (0.01..10). < 1 = sparse, grainy tail. */
    double reflectionDensity = 1.0;
    /** Multiplier of the speed of sound (0.1..5), without changing anything else of the medium. */
    double speedOfSoundScale = 1.0;
    /** Multiplier of sound absorption in the medium (0..50). 0 = lossless gas. */
    double mediumAbsorptionScale = 1.0;
    /** Time stretch of the finished impulse response (0.25..4); also transposes its spectrum by 1/k. */
    double irStretch = 1.0;
    /** Freeze: from freezeTimeS on, the diffuse tail keeps its level and colour instead of decaying. */
    bool freeze = false;
    double freezeTimeS = 0.2;

    /** True when enabled and at least one value differs from neutral (the result is not physical). */
    bool active() const;
};

namespace creative {

/** Length of the impulse response when the tail is frozen (s): held level, then a fade-out. */
inline constexpr double kFreezeLengthS = 12.0;
inline constexpr double kFreezeFadeS = 2.0;

/** Scales room and positions. Call before the simulation. */
void applyGeometry(SceneDesc& scene, const CreativeSettings& c);
/** Speed of sound and medium absorption (incl. decay stretch). Call after computeMedium and material resolution. */
void applyMedium(MediumProperties& m, const CreativeSettings& c);
/** Wall absorption: scale, tilt, decay stretch (band values and the angle model alike). */
void applySurfaces(ShoeboxRoom& room, const CreativeSettings& c);
/**
 * Freezes the energy histogram: from freezeTimeS the energy per bin is held at its level around
 * that moment, up to kFreezeLengthS, with a raised-cosine fade over the last kFreezeFadeS.
 */
void freezeHistogram(EnergyHistogram& h, double freezeTimeS);
/**
 * Band-limited time stretch of a signal by factor k (windowed sinc; anti-aliased when k < 1).
 * Energy is preserved (amplitude / sqrt(k)). The result is cut at maxSamples with a short fade.
 */
std::vector<double> stretch(const std::vector<double>& x, double k, std::size_t maxSamples);

} // namespace creative
} // namespace space
