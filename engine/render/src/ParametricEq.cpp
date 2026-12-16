#include "space/render/ParametricEq.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace space::render {

namespace {

constexpr int kStep = 4;             // samples between coefficient updates while gliding
constexpr double kGlideSeconds = 0.008;  // time constant of each of the two smoothing stages
constexpr double kFadeSeconds = 0.01;

struct Section { double g, k, m0, m1, m2; };

EqBandSettings clamped(EqBandSettings b) {
    b.frequencyHz = std::clamp(b.frequencyHz, EqLimits::minFrequencyHz, EqLimits::maxFrequencyHz);
    b.gainDb = std::clamp(b.gainDb, EqLimits::minGainDb, EqLimits::maxGainDb);
    b.q = std::clamp(b.q, EqLimits::minQ, EqLimits::maxQ);
    b.slopeDbPerOct = std::clamp((b.slopeDbPerOct + 6) / 12 * 12, 12, 48);
    const int t = static_cast<int>(b.type);
    if (t < 0 || t >= kNumEqFilterTypes) b.type = EqFilterType::Bell;
    return b;
}

int sectionsFor(const EqBandSettings& b) { return eqTypeUsesSlope(b.type) ? b.slopeDbPerOct / 12 : 1; }

/** Prewarped cutoff tan(pi f / fs), kept below Nyquist. */
double warp(double f, double fs) { return std::tan(std::numbers::pi * std::min(f, 0.49 * fs) / fs); }

/**
 * Second-order section i of n for the band (analog prototype in SVF form). Pass filters steeper
 * than 12 dB/oct are Butterworth cascades; the user Q scales the most resonant section, so Q 0.707
 * gives a maximally flat response at every slope.
 */
Section section(EqFilterType type, double f, double gainDb, double q, int i, int n, double fs) {
    const double g0 = warp(f, fs);
    const double A = std::pow(10.0, gainDb / 40.0);
    switch (type) {
        case EqFilterType::Bell: {
            const double k = 1.0 / (q * A);
            return {g0, k, 1.0, k * (A * A - 1.0), 0.0};
        }
        case EqFilterType::LowShelf: {
            const double k = 1.0 / q;
            return {g0 / std::sqrt(A), k, 1.0, k * (A - 1.0), A * A - 1.0};
        }
        case EqFilterType::HighShelf: {
            const double k = 1.0 / q;
            return {g0 * std::sqrt(A), k, A * A, k * (1.0 - A) * A, 1.0 - A * A};
        }
        case EqFilterType::Notch: {
            const double k = 1.0 / q;
            return {g0, k, 1.0, -k, 0.0};
        }
        case EqFilterType::HighPass:
        case EqFilterType::LowPass: {
            double qs = 1.0 / (2.0 * std::cos(std::numbers::pi * (2.0 * i + 1.0) / (4.0 * n)));
            if (i == n - 1) qs *= q * std::numbers::sqrt2;  // the last (most resonant) section carries the user Q
            const double k = 1.0 / qs;
            if (type == EqFilterType::HighPass) return {g0, k, 1.0, -k, -1.0};
            return {g0, k, 0.0, 0.0, 1.0};
        }
    }
    return {g0, 1.0, 1.0, 0.0, 0.0};
}

} // namespace

double eqBandMagnitudeDb(const EqBandSettings& raw, double frequencyHz, double sampleRate) {
    if (!raw.enabled) return 0.0;
    const auto b = clamped(raw);
    const int n = sectionsFor(b);
    const double w = warp(std::clamp(frequencyHz, 1.0, 0.4999 * sampleRate), sampleRate);
    std::complex<double> h{1.0, 0.0};
    for (int i = 0; i < n; ++i) {
        const auto sc = section(b.type, b.frequencyHz, b.gainDb, b.q, i, n, sampleRate);
        const std::complex<double> s{0.0, w / sc.g};
        const auto d = s * s + sc.k * s + 1.0;
        h *= (sc.m0 * d + sc.m1 * s + sc.m2) / d;
    }
    return 20.0 * std::log10(std::max(std::abs(h), 1e-12));
}

void ParametricEq::prepare(double sampleRate) {
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    glideCoef = 1.0 - std::exp(-static_cast<double>(kStep) / (kGlideSeconds * fs));
    mixStep = 1.0 / (kFadeSeconds * fs);
    outStep = 1.0 - std::exp(-1.0 / (kGlideSeconds * fs));  // one-pole glide of the output gain
    reset();
}

void ParametricEq::reset() {
    for (auto& b : bands) {
        b.type = b.target.type;
        b.sections = sectionsFor(b.target);
        snap(b);
        b.mixTarget = b.target.enabled ? 1.0 : 0.0;
        b.mix = b.mixTarget;
        for (auto& ch : b.s) for (auto& st : ch) st = {0.0, 0.0};
        updateCoefficients(b);
    }
    outGain = outGainTarget;
}

void ParametricEq::snap(Band& b) {
    b.logF = b.midF = std::log(b.target.frequencyHz);
    b.gain = b.midG = b.target.gainDb;
    b.logQ = b.midQ = std::log(b.target.q);
    b.gliding = false;
}

void ParametricEq::updateCoefficients(Band& b) const {
    const double f = std::exp(b.logF), q = std::exp(b.logQ);
    for (int i = 0; i < b.sections; ++i) {
        const auto sc = section(b.type, f, b.gain, q, i, b.sections, fs);
        auto& c = b.c[static_cast<std::size_t>(i)];
        c.a1 = 1.0 / (1.0 + sc.g * (sc.g + sc.k));
        c.a2 = sc.g * c.a1;
        c.a3 = sc.g * c.a2;
        c.m0 = sc.m0;
        c.m1 = sc.m1;
        c.m2 = sc.m2;
    }
}

void ParametricEq::setBand(int index, const EqBandSettings& raw) {
    if (index < 0 || index >= kMaxBands) return;
    auto& b = bands[static_cast<std::size_t>(index)];
    const auto t = clamped(raw);
    const auto& o = b.target;
    if (t.enabled == o.enabled && t.type == o.type && t.frequencyHz == o.frequencyHz && t.gainDb == o.gainDb && t.q == o.q &&
        t.slopeDbPerOct == o.slopeDbPerOct)
        return; // called every block with the same values: nothing to do
    b.target = t;
    if (!t.enabled) { b.mixTarget = 0.0; return; }
    const bool swap = t.type != b.type || sectionsFor(t) != b.sections;
    if (b.mix <= 0.0) {
        // Silent band: take the new settings at once (no glide from stale values).
        b.type = t.type;
        b.sections = sectionsFor(t);
        snap(b);
        for (auto& ch : b.s) for (auto& st : ch) st = {0.0, 0.0};
        updateCoefficients(b);
        b.mixTarget = 1.0;
    } else if (swap) {
        b.mixTarget = 0.0;  // fade out; process() swaps the shape at silence and fades back in
    } else {
        b.mixTarget = 1.0;
        b.gliding = true;
    }
}

void ParametricEq::setOutputGainDb(double db) {
    outGainTarget = std::pow(10.0, std::clamp(db, EqLimits::minGainDb, EqLimits::maxGainDb) / 20.0);
}

bool ParametricEq::isTransparent() const {
    for (const auto& b : bands)
        if (b.mix > 0.0 || b.mixTarget > 0.0 || b.target.enabled) return false;  // enabled + silent = shape swap pending
    return outGain == 1.0 && outGainTarget == 1.0;
}

void ParametricEq::glide(Band& b) {
    // Two cascaded one-pole stages (critically damped): the move starts and ends gently, so no
    // coefficient step is large enough to be heard as zipper noise even on +-24 dB jumps.
    const double tf = std::log(b.target.frequencyHz), tg = b.target.gainDb, tq = std::log(b.target.q);
    b.midF += (tf - b.midF) * glideCoef;
    b.midG += (tg - b.midG) * glideCoef;
    b.midQ += (tq - b.midQ) * glideCoef;
    b.logF += (b.midF - b.logF) * glideCoef;
    b.gain += (b.midG - b.gain) * glideCoef;
    b.logQ += (b.midQ - b.logQ) * glideCoef;
    if (std::abs(tf - b.logF) < 1e-4 && std::abs(tg - b.gain) < 1e-3 && std::abs(tq - b.logQ) < 1e-4 &&
        std::abs(tf - b.midF) < 1e-4 && std::abs(tg - b.midG) < 1e-3 && std::abs(tq - b.midQ) < 1e-4) {
        b.logF = b.midF = tf;
        b.gain = b.midG = tg;
        b.logQ = b.midQ = tq;
        b.gliding = false;
    }
    updateCoefficients(b);
}

void ParametricEq::processBand(Band& b, float* const* ch, int numChannels, int start, int n) {
    const bool fading = b.mix != b.mixTarget;
    double mixEnd = b.mix;
    for (int c = 0; c < numChannels; ++c) {
        float* x = ch[c] + start;
        auto& state = b.s[static_cast<std::size_t>(c)];
        if (!fading && b.sections == 1) {
            // Most common case: one section, fully on. Coefficients and state in registers.
            const auto cf = b.c[0];
            double s1 = state[0][0], s2 = state[0][1];
            for (int i = 0; i < n; ++i) {
                const double v0 = x[i];
                const double v3 = v0 - s2;
                const double v1 = cf.a1 * s1 + cf.a2 * v3;
                const double v2 = s2 + cf.a2 * s1 + cf.a3 * v3;
                s1 = 2.0 * v1 - s1;
                s2 = 2.0 * v2 - s2;
                x[i] = static_cast<float>(cf.m0 * v0 + cf.m1 * v1 + cf.m2 * v2);
            }
            state[0][0] = s1;
            state[0][1] = s2;
            continue;
        }
        double mix = b.mix;
        for (int i = 0; i < n; ++i) {
            const double in = x[i];
            double v = in;
            for (int k = 0; k < b.sections; ++k) {
                const auto& cf = b.c[static_cast<std::size_t>(k)];
                auto& st = state[static_cast<std::size_t>(k)];
                const double v3 = v - st[1];
                const double v1 = cf.a1 * st[0] + cf.a2 * v3;
                const double v2 = st[1] + cf.a2 * st[0] + cf.a3 * v3;
                st[0] = 2.0 * v1 - st[0];
                st[1] = 2.0 * v2 - st[1];
                v = cf.m0 * v + cf.m1 * v1 + cf.m2 * v2;
            }
            if (fading) {
                mix = b.mixTarget > mix ? std::min(b.mixTarget, mix + mixStep) : std::max(b.mixTarget, mix - mixStep);
                v = in + mix * (v - in);
            }
            x[i] = static_cast<float>(v);
        }
        mixEnd = mix;  // every channel ramps from the same start
    }
    b.mix = mixEnd;
}

void ParametricEq::process(float* const* channels, int numChannels, int n) {
    numChannels = std::clamp(numChannels, 0, kMaxChannels);
    if (n <= 0 || numChannels == 0 || isTransparent()) return;
    // Bands are in series: each one runs over the whole block in turn. Only a gliding band is cut
    // into kStep-sample pieces (new coefficients for every piece).
    for (auto& b : bands) {
        if (b.mix <= 0.0 && b.mixTarget <= 0.0) {
            for (auto& chs : b.s) for (auto& st : chs) st = {0.0, 0.0};
            if (!b.target.enabled) continue;
            // Faded out for a shape change: swap now and fade back in.
            b.type = b.target.type;
            b.sections = sectionsFor(b.target);
            snap(b);
            updateCoefficients(b);
            b.mixTarget = 1.0;
        }
        int start = 0;
        while (b.gliding && start < n) {
            const int len = std::min(kStep, n - start);
            glide(b);
            processBand(b, channels, numChannels, start, len);
            start += len;
        }
        if (start < n) processBand(b, channels, numChannels, start, n - start);
    }
    if (outGain != 1.0 || outGainTarget != 1.0) {
        for (int i = 0; i < n; ++i) {
            if (outGain != outGainTarget) {
                outGain += (outGainTarget - outGain) * outStep;
                if (std::abs(outGainTarget - outGain) < 1e-7) outGain = outGainTarget;
            }
            for (int c = 0; c < numChannels; ++c) channels[c][i] = static_cast<float>(channels[c][i] * outGain);
        }
    }
}

} // namespace space::render
