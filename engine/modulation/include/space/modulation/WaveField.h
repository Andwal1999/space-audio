#pragma once
#include <array>
#include <cstdint>

/**
 * LIQUID WAVE GENERATOR (docs/adr/0010-liquid-wave-generator.md).
 *
 * A 2D "liquid surface" (a basin, coordinates -1..1 in both directions) on which up to four
 * independent wave sources make waves. The value of the surface at one point, the probe, is the
 * modulation signal (-1..1) that SpaceReverb uses to modulate its real-time reverb parameters.
 *
 * Real-time rules: no allocation, no locks, no exceptions, bounded work per step. Everything the
 * field needs is in WaveState (plain data), so the editor can draw exactly the surface the audio
 * thread reads, from a copy, without touching the audio thread.
 */
namespace space::modulation {

enum class WaveType : int { Sine = 0, Circular, Ripple, Shockwave, Interference, Turbulence, Vortex };
inline constexpr int kNumWaveTypes = 7;

/** How the waves of the sources are combined. */
enum class MixMode : int {
    Sum = 0,      ///< superposition (linear sum, soft-limited only above 0.9)
    Product,      ///< each source modulates the others (ring modulation of the waves)
    Strongest     ///< the locally strongest wave dominates (smooth, no switching jumps)
};
inline constexpr int kNumMixModes = 3;

inline constexpr int kMaxWaveSources = 4;
inline constexpr int kMaxEmissions = 12;   ///< ripples / shock fronts alive at the same time per source

/** User settings of one source (what the parameters say). */
struct WaveSourceSettings {
    bool enabled = false;
    WaveType type = WaveType::Circular;
    float frequencyHz = 0.5f;   ///< 0.01..20 Hz: oscillation rate, or drops / shocks per second
    float amplitude = 1.0f;     ///< 0..1
    float speed = 0.5f;         ///< 0.05..5 basin units per second (the basin is 2 units wide)
    float phase = 0.0f;         ///< 0..1 turn
    float damping = 0.2f;       ///< 0..1: loss with distance and age
    float turbulence = 0.0f;    ///< 0..1: irregular disturbance of the surface (domain warp, roughness)
    float x = 0.0f, y = 0.0f;   ///< position in the basin, -1..1
};

struct WaveSettings {
    bool enabled = false;
    std::array<WaveSourceSettings, kMaxWaveSources> sources{};
    MixMode mix = MixMode::Sum;
    float probeX = 0.5f, probeY = 0.0f;   ///< where the surface is read
};

/** Smoothed state of one source: everything the field function needs. Plain data. */
struct WaveSourceState {
    float gain = 0.0f;          ///< smoothed amplitude (0 when disabled)
    float logFreq = 0.0f;       ///< ln(Hz), smoothed
    float logSpeed = 0.0f;      ///< ln(units/s), smoothed
    float phase = 0.0f;         ///< turns, smoothed along the shortest way
    float damping = 0.0f, turbulence = 0.0f, x = 0.0f, y = 0.0f;
    /** Direction of plane waves / of the flow (radians), smoothed: it never flips when the source crosses the centre. */
    float direction = 0.0f;
    int type = 1, prevType = 1;
    float typeMix = 1.0f;       ///< 0..1 crossfade from prevType to type (1 = only type)
    double cycle = 0.0;         ///< oscillation accumulator, turns in [0, 1)
    float flow = 0.0f;          ///< turbulence advection, noise lattice units in [0, 256)
    float noiseT = 0.0f;        ///< turbulence evolution, noise lattice units in [0, 256)
    int numEmissions = 0;
    std::array<float, kMaxEmissions> ages{};  ///< seconds since each ripple / shock was emitted, newest first
    float frequency() const;
    float speed() const;
};

struct WaveState {
    std::array<WaveSourceState, kMaxWaveSources> sources{};
    int mix = 0, prevMix = 0;
    float mixFade = 1.0f;
    float probeX = 0.5f, probeY = 0.0f;
    float warpT = 0.0f;          ///< time of the turbulence warp noise, lattice units in [0, 256)
    std::uint64_t steps = 0;    ///< generator steps since reset (the editor sees whether audio runs)
    float output = 0.0f;        ///< last value at the probe
};

/** Value (-gain..gain) of one source's wave of the given type at (x, y). */
float evaluateSource(const WaveState& st, int sourceIndex, int type, float x, float y);
/** Value of one source at (x, y) including its type crossfade. */
float evaluateSource(const WaveState& st, int sourceIndex, float x, float y);
/** The mixed surface at (x, y), -1..1. */
float evaluateField(const WaveState& st, float x, float y);

/** Periodic 3D gradient noise in -1..1 (period 256 in every lattice direction). Exposed for tests. */
float gradientNoise(float x, float y, float z);

/** Steps the surface in time and smooths the settings so that no change makes a jump. */
class WaveGenerator {
public:
    /** Start from the settings with no smoothing (state at rest, accumulators at zero). */
    void reset(const WaveSettings& s);
    /** Continue from a state (the editor's local animation when audio is not running). */
    void setState(const WaveState& s) { st = s; initialised = true; }
    /** Advance by dt seconds (at most 0.1 s per call is meaningful) and return the value at the probe. */
    float step(const WaveSettings& s, float dt);
    const WaveState& state() const { return st; }

private:
    WaveState st{};
    bool initialised = false;
};

} // namespace space::modulation
