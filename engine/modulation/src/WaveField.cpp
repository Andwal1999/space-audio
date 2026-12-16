#include "space/modulation/WaveField.h"
#include <algorithm>
#include <cmath>

namespace space::modulation {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kRippleWavelength = 0.12f;  // basin units: ripples look like ripples at any speed
constexpr float kRippleWidth = 0.07f;       // sigma of a ripple packet
constexpr float kShockRise = 0.004f;        // s, rise of a shock front (no step in the signal)

// ---- periodic gradient noise (Perlin 1985/2002 style), period 256 in each direction
struct Perm {
    std::uint8_t p[512];
    constexpr Perm() : p{} {
        std::uint8_t a[256]{};
        for (int i = 0; i < 256; ++i) a[i] = static_cast<std::uint8_t>(i);
        std::uint32_t seed = 0x5eed1234u;
        for (int i = 255; i > 0; --i) {   // Fisher-Yates with a fixed LCG: same table everywhere
            seed = seed * 1664525u + 1013904223u;
            const int j = static_cast<int>((seed >> 8) % static_cast<std::uint32_t>(i + 1));
            const auto t = a[i]; a[i] = a[j]; a[j] = t;
        }
        for (int i = 0; i < 512; ++i) p[i] = a[i & 255];
    }
};
constexpr Perm kPerm{};

inline float fade(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
inline float lerp(float a, float b, float t) { return a + t * (b - a); }
inline float grad(int h, float x, float y, float z) {
    switch (h & 15) {  // the 12 cube-edge directions (4 repeated)
        case 0: return x + y;   case 1: return -x + y;  case 2: return x - y;   case 3: return -x - y;
        case 4: return x + z;   case 5: return -x + z;  case 6: return x - z;   case 7: return -x - z;
        case 8: return y + z;   case 9: return -y + z;  case 10: return y - z;  case 11: return -y - z;
        case 12: return x + y;  case 13: return -y + z; case 14: return -x + y; default: return -y - z;
    }
}

inline float smoothstep01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/** Identity up to 0.9, then a smooth knee to 1 (superposed waves never exceed the range). */
inline float knee(float x) {
    const float a = std::fabs(x);
    if (a <= 0.9f) return x;
    return std::copysign(0.9f + 0.1f * std::tanh((a - 0.9f) / 0.1f), x);
}

inline float attenuation(float r, float damping) { return std::exp(-3.0f * damping * r) / std::sqrt(1.0f + 2.0f * r); }

/** Unit direction of the plane wave / of the interference pair / of the flow (smoothed, see step()). */
inline void direction(const WaveSourceState& s, float& dx, float& dy) {
    dx = std::cos(s.direction);
    dy = std::sin(s.direction);
}

/** Target direction: from the source towards the basin centre; undefined (keep) near the centre. */
inline bool targetDirection(float x, float y, float& angle) {
    if (x * x + y * y < 0.15f * 0.15f) return false;
    angle = std::atan2(-y, -x);
    return true;
}

constexpr float kPiF = 3.14159265358979323846f;

/** Lifetime of a ripple / shock front: until it has left the basin, or until kMaxEmissions newer ones exist. */
inline float emissionLifetime(float freq, float speed) {
    return std::min(3.4f / speed + 0.5f, static_cast<float>(kMaxEmissions) / std::max(freq, 1e-3f));
}

/** Fades an emission out smoothly before it is dropped (no jump when it leaves the list). */
inline float lifeWeight(float age, float lifetime) {
    return 1.0f - smoothstep01((age - 0.75f * lifetime) / (0.25f * lifetime));
}

/** Spatial frequency of the turbulence noise (lattice cells per basin unit). */
inline float turbulenceScale(float freq, float speed) { return std::clamp(1.2f * freq / speed, 0.3f, 12.0f); }

inline float wrap256(float v) {
    v = std::fmod(v, 256.0f);
    return v < 0.0f ? v + 256.0f : v;
}

} // namespace

float WaveSourceState::frequency() const { return std::exp(logFreq); }
float WaveSourceState::speed() const { return std::exp(logSpeed); }

float gradientNoise(float x, float y, float z) {
    const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
    const int X = static_cast<int>(fx) & 255, Y = static_cast<int>(fy) & 255, Z = static_cast<int>(fz) & 255;
    x -= fx; y -= fy; z -= fz;
    const float u = fade(x), v = fade(y), w = fade(z);
    const auto& p = kPerm.p;
    const int A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z, B = p[X + 1] + Y, BA = p[B] + Z, BB = p[B + 1] + Z;
    const float r = lerp(lerp(lerp(grad(p[AA], x, y, z), grad(p[BA], x - 1, y, z), u),
                              lerp(grad(p[AB], x, y - 1, z), grad(p[BB], x - 1, y - 1, z), u), v),
                         lerp(lerp(grad(p[AA + 1], x, y, z - 1), grad(p[BA + 1], x - 1, y, z - 1), u),
                              lerp(grad(p[AB + 1], x, y - 1, z - 1), grad(p[BB + 1], x - 1, y - 1, z - 1), u), v),
                         w);
    return std::clamp(r, -1.0f, 1.0f);
}

float evaluateSource(const WaveState& st, int index, int type, float x, float y) {
    const auto& s = st.sources[static_cast<std::size_t>(index)];
    if (s.gain < 1e-5f) return 0.0f;
    // Turbulence: the surface is pushed around irregularly (domain warp), for every wave type.
    if (s.turbulence > 1e-4f) {
        const float amt = 0.35f * s.turbulence, t = st.warpT + 37.0f * static_cast<float>(index);
        const float wx = gradientNoise(x * 1.7f + 11.3f, y * 1.7f, t);
        const float wy = gradientNoise(x * 1.7f, y * 1.7f + 23.7f, t + 101.0f);
        x += amt * wx;
        y += amt * wy;
    }
    const float freq = s.frequency(), speed = s.speed();
    const float k = kTwoPi * freq / speed;  // wave number: wavelength = speed / frequency
    const float phi = kTwoPi * static_cast<float>(s.cycle + static_cast<double>(s.phase));
    const float dx = x - s.x, dy = y - s.y;
    const float r = std::sqrt(dx * dx + dy * dy);
    float value = 0.0f;

    switch (static_cast<WaveType>(type)) {
        case WaveType::Sine: {  // plane wave travelling from the source towards the basin centre
            float ux, uy;
            direction(s, ux, uy);
            const float u = dx * ux + dy * uy;
            value = std::sin(phi - k * u) * std::exp(-3.0f * s.damping * std::fabs(u));
            break;
        }
        case WaveType::Circular:
            value = std::sin(phi - k * r) * attenuation(r, s.damping);
            break;
        case WaveType::Ripple: {  // drops: expanding packets of short ripples
            const float life = emissionLifetime(freq, speed);
            for (int e = 0; e < s.numEmissions; ++e) {
                const float age = s.ages[static_cast<std::size_t>(e)];
                const float radius = speed * age, q = r - radius;
                if (std::fabs(q) > 4.0f * kRippleWidth) continue;
                const float env = std::exp(-q * q / (2.0f * kRippleWidth * kRippleWidth));
                value += std::cos(kTwoPi * q / kRippleWavelength) * env * std::exp(-3.0f * s.damping * age)
                         * lifeWeight(age, life) / std::sqrt(1.0f + 2.0f * radius);
            }
            break;
        }
        case WaveType::Shockwave: {  // Friedlander pulse: sharp rise, decay, small negative phase
            const float life = emissionLifetime(freq, speed);
            const float tPos = std::min(0.15f, 0.35f / freq);  // positive phase duration
            const float spatial = attenuation(r, s.damping);
            for (int e = 0; e < s.numEmissions; ++e) {
                const float age = s.ages[static_cast<std::size_t>(e)];
                const float tau = age - r / speed;  // time since the front passed this point
                if (tau <= 0.0f || tau > 8.0f * tPos) continue;
                const float onset = smoothstep01(tau / kShockRise);
                value += (1.0f - tau / tPos) * std::exp(-tau / tPos) * onset * spatial * lifeWeight(age, life);
            }
            break;
        }
        case WaveType::Interference: {  // two coherent point sources across the propagation direction
            float ux, uy;
            direction(s, ux, uy);
            const float sep = std::clamp(0.75f * speed / freq, 0.02f, 0.8f);
            const float ax = dx + uy * sep, ay = dy - ux * sep, bx = dx - uy * sep, by = dy + ux * sep;
            const float r1 = std::sqrt(ax * ax + ay * ay), r2 = std::sqrt(bx * bx + by * by);
            value = 0.5f * (std::sin(phi - k * r1) * attenuation(r1, s.damping) + std::sin(phi - k * r2) * attenuation(r2, s.damping));
            break;
        }
        case WaveType::Turbulence: {  // fractal noise carried by a flow, 1..4 octaves
            const float kk = turbulenceScale(freq, speed);
            float ux, uy;
            direction(s, ux, uy);
            // Coordinates along / across the flow (the flow runs from the source towards the centre).
            // The phase picks another region of the (periodic) noise: a different but equally valid surface.
            const float along = (dx * ux + dy * uy) * kk - s.flow + 256.0f * s.phase, across = (-dx * uy + dy * ux) * kk;
            const float octaves = 1.0f + 3.0f * s.turbulence;
            float sum = 0.0f, norm = 0.0f, amp = 1.0f, scale = 1.0f;
            for (int o = 0; o < 4; ++o) {
                const float w = std::clamp(octaves - static_cast<float>(o), 0.0f, 1.0f);
                if (w <= 0.0f) break;
                sum += w * amp * gradientNoise(along * scale, across * scale + 17.0f * static_cast<float>(o), s.noiseT * scale);
                norm += w * amp;
                amp *= 0.5f;
                scale *= 2.0f;
            }
            value = std::tanh(2.2f * sum / norm) * std::exp(-1.5f * s.damping * r);
            break;
        }
        case WaveType::Vortex: {  // two spiral arms rotating around the source
            const float theta = std::atan2(dy, dx);
            value = std::sin(2.0f * theta + phi - k * r) * attenuation(r, s.damping) * (r / (r + 0.06f));
            break;
        }
    }
    return value * s.gain;
}

float evaluateSource(const WaveState& st, int index, float x, float y) {
    const auto& s = st.sources[static_cast<std::size_t>(index)];
    if (s.typeMix >= 1.0f || s.prevType == s.type) return evaluateSource(st, index, s.type, x, y);
    return (1.0f - s.typeMix) * evaluateSource(st, index, s.prevType, x, y) + s.typeMix * evaluateSource(st, index, s.type, x, y);
}

namespace {
float mixValues(int mode, const std::array<float, kMaxWaveSources>& v, const WaveState& st) {
    switch (static_cast<MixMode>(mode)) {
        case MixMode::Sum: {
            float sum = 0.0f;
            for (float a : v) sum += a;
            return knee(sum);
        }
        case MixMode::Product: {
            // A silent source is a factor 1 (neutral); a full one is its own wave. The last factor
            // keeps the result at 0 when every source is off.
            float prod = 1.0f, allOff = 1.0f;
            for (int i = 0; i < kMaxWaveSources; ++i) {
                const float g = std::clamp(st.sources[static_cast<std::size_t>(i)].gain, 0.0f, 1.0f);
                prod *= 1.0f - g + v[static_cast<std::size_t>(i)];
                allOff *= 1.0f - g;
            }
            return knee(prod * (1.0f - allOff));
        }
        case MixMode::Strongest: {
            float num = 0.0f, den = 1e-9f;
            for (float a : v) {
                const float w = a * a * a * a;
                num += w * a;
                den += w;
            }
            return knee(num / den);
        }
    }
    return 0.0f;
}
} // namespace

float evaluateField(const WaveState& st, float x, float y) {
    std::array<float, kMaxWaveSources> v{};
    for (int i = 0; i < kMaxWaveSources; ++i) v[static_cast<std::size_t>(i)] = evaluateSource(st, i, x, y);
    if (st.mixFade >= 1.0f || st.prevMix == st.mix) return mixValues(st.mix, v, st);
    return (1.0f - st.mixFade) * mixValues(st.prevMix, v, st) + st.mixFade * mixValues(st.mix, v, st);
}

namespace {
/** Fastest movement of a source or of the probe, basin units per second. */
constexpr float kMaxMoveSpeed = 2.0f;
/**
 * Moving a source (or the probe) sweeps the phase of its waves at every point by k per unit moved.
 * The movement is limited so that this sweep stays below 10 cycles per second: a fast drag or an
 * automation jump can never turn the waves into an audio-rate modulation.
 */
float maxMove(const WaveSourceState& ss) {
    const float k = 2.0f * kPiF * ss.frequency() / ss.speed();
    return std::min(kMaxMoveSpeed, 2.0f * kPiF * 10.0f / std::max(k, 1e-3f));
}
/** One-pole approach towards the target with the step length limited to maxStep. */
void moveTowards(float& x, float& y, float tx, float ty, float a, float maxStep) {
    float dx = (tx - x) * a, dy = (ty - y) * a;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > maxStep && len > 0.0f) { dx *= maxStep / len; dy *= maxStep / len; }
    x += dx;
    y += dy;
}

float clampFreq(float f) { return std::clamp(f, 0.01f, 20.0f); }
float clampSpeed(float v) { return std::clamp(v, 0.05f, 5.0f); }
int clampType(WaveType t) { return std::clamp(static_cast<int>(t), 0, kNumWaveTypes - 1); }
int clampMix(MixMode m) { return std::clamp(static_cast<int>(m), 0, kNumMixModes - 1); }
float targetGain(const WaveSettings& s, const WaveSourceSettings& src) {
    return s.enabled && src.enabled ? std::clamp(src.amplitude, 0.0f, 1.0f) : 0.0f;
}
} // namespace

void WaveGenerator::reset(const WaveSettings& s) {
    st = WaveState{};
    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& src = s.sources[static_cast<std::size_t>(i)];
        auto& ss = st.sources[static_cast<std::size_t>(i)];
        ss.gain = targetGain(s, src);
        ss.logFreq = std::log(clampFreq(src.frequencyHz));
        ss.logSpeed = std::log(clampSpeed(src.speed));
        ss.phase = src.phase - std::floor(src.phase);
        ss.damping = std::clamp(src.damping, 0.0f, 1.0f);
        ss.turbulence = std::clamp(src.turbulence, 0.0f, 1.0f);
        ss.x = std::clamp(src.x, -1.0f, 1.0f);
        ss.y = std::clamp(src.y, -1.0f, 1.0f);
        ss.type = ss.prevType = clampType(src.type);
        ss.typeMix = 1.0f;
        float angle = 0.0f;
        ss.direction = targetDirection(ss.x, ss.y, angle) ? angle : 0.0f;
    }
    st.mix = st.prevMix = clampMix(s.mix);
    st.mixFade = 1.0f;
    st.probeX = std::clamp(s.probeX, -1.0f, 1.0f);
    st.probeY = std::clamp(s.probeY, -1.0f, 1.0f);
    st.output = evaluateField(st, st.probeX, st.probeY);
    initialised = true;
}

float WaveGenerator::step(const WaveSettings& s, float dt) {
    if (!initialised) reset(s);
    dt = std::clamp(dt, 0.0f, 0.1f);
    const float a = 1.0f - std::exp(-dt / 0.05f);   // 50 ms smoothing of the settings
    const float ap = 1.0f - std::exp(-dt / 0.08f);  // 80 ms for positions (dragging stays smooth)
    // 300 ms for frequency and speed: they change the wavelength, and with it the phase at every
    // distance from the source; faster glides would sweep the surface audibly fast.
    const float af = 1.0f - std::exp(-dt / 0.3f);
    const float fadeStep = dt / 0.15f;               // 150 ms crossfade of wave type / mix mode

    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& src = s.sources[static_cast<std::size_t>(i)];
        auto& ss = st.sources[static_cast<std::size_t>(i)];
        ss.gain += (targetGain(s, src) - ss.gain) * a;
        ss.logFreq += (std::log(clampFreq(src.frequencyHz)) - ss.logFreq) * af;
        ss.logSpeed += (std::log(clampSpeed(src.speed)) - ss.logSpeed) * af;
        const float oldPhase = ss.phase;
        float d = src.phase - ss.phase;
        d -= std::round(d);  // shortest way around the circle
        ss.phase += d * a;
        ss.phase -= std::floor(ss.phase);
        ss.damping += (std::clamp(src.damping, 0.0f, 1.0f) - ss.damping) * a;
        ss.turbulence += (std::clamp(src.turbulence, 0.0f, 1.0f) - ss.turbulence) * a;
        moveTowards(ss.x, ss.y, std::clamp(src.x, -1.0f, 1.0f), std::clamp(src.y, -1.0f, 1.0f), ap, maxMove(ss) * dt);
        // Direction turns smoothly (shortest way, 250 ms), so a source dragged across the centre
        // rotates its plane waves instead of flipping them.
        if (float angle = 0.0f; targetDirection(ss.x, ss.y, angle)) {
            float da = angle - ss.direction;
            da -= 2.0f * kPiF * std::round(da / (2.0f * kPiF));
            ss.direction += da * (1.0f - std::exp(-dt / 0.25f));
            ss.direction -= 2.0f * kPiF * std::round(ss.direction / (2.0f * kPiF));
        }

        const int t = clampType(src.type);
        if (t != ss.type) {
            ss.prevType = ss.type;
            ss.type = t;
            ss.typeMix = 0.0f;
        }
        ss.typeMix = std::min(1.0f, ss.typeMix + fadeStep);

        // Oscillation, and emission of ripples / shock fronts once per cycle (also kept for the other
        // types, so switching to ripples or shocks starts from a running state).
        const float freq = ss.frequency(), speed = ss.speed();
        const double c0 = ss.cycle + static_cast<double>(oldPhase);
        ss.cycle += static_cast<double>(freq) * dt;
        const double c1 = ss.cycle + static_cast<double>(ss.phase);
        const float life = emissionLifetime(freq, speed);
        int n = ss.numEmissions;
        for (int e = 0; e < n; ++e) ss.ages[static_cast<std::size_t>(e)] += dt;
        while (n > 0 && ss.ages[static_cast<std::size_t>(n - 1)] > life) --n;
        const auto crossings = static_cast<int>(std::min(std::floor(c1) - std::floor(c0), static_cast<double>(kMaxEmissions)));
        for (int c = crossings; c >= 1; --c) {
            // Age of the emission: how long ago the cycle crossed the integer (oldest crossing first).
            const double at = std::floor(c1) - (c - 1);
            const float age = static_cast<float>(std::clamp((c1 - at) / std::max(static_cast<double>(freq), 1e-3), 0.0, static_cast<double>(dt)));
            for (int e = std::min(n, kMaxEmissions - 1); e > 0; --e) ss.ages[static_cast<std::size_t>(e)] = ss.ages[static_cast<std::size_t>(e - 1)];
            ss.ages[0] = age;
            n = std::min(n + 1, kMaxEmissions);
        }
        ss.numEmissions = n;
        ss.cycle -= std::floor(ss.cycle);
        ss.flow = wrap256(ss.flow + turbulenceScale(freq, speed) * speed * dt);
        ss.noiseT = wrap256(ss.noiseT + 0.5f * freq * dt);
    }

    const int m = clampMix(s.mix);
    if (m != st.mix) {
        st.prevMix = st.mix;
        st.mix = m;
        st.mixFade = 0.0f;
    }
    st.mixFade = std::min(1.0f, st.mixFade + fadeStep);
    {
        float limit = kMaxMoveSpeed;
        for (const auto& ss : st.sources) if (ss.gain > 1e-4f) limit = std::min(limit, maxMove(ss));
        moveTowards(st.probeX, st.probeY, std::clamp(s.probeX, -1.0f, 1.0f), std::clamp(s.probeY, -1.0f, 1.0f), ap, limit * dt);
    }
    st.warpT = wrap256(st.warpT + 0.6f * dt);
    ++st.steps;
    st.output = evaluateField(st, st.probeX, st.probeY);
    return st.output;
}

} // namespace space::modulation
