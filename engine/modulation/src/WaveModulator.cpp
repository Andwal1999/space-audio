#include "space/modulation/WaveModulator.h"
#include <algorithm>
#include <cmath>

namespace space::modulation {

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kShelfHz = 1500.0f;
constexpr float kDepthSmoothingS = 0.05f;
/** Largest change of the delay per sample: limits the pitch wobble of the reverb input to +-10 %. */
constexpr float kDelaySlew = 0.1f;
/** Below the limit the delay follows its target with this time constant (samples at 48 kHz scale). */
constexpr float kDelayFollowS = 0.004f;
/** Per-sample smoothing of the stage values (rounds the corners of the control-rate segments). */
constexpr float kStageSmoothingS = 0.001f;

inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

/** Release time of the |m| peak follower used for the level compensation. */
constexpr float kPeakReleaseS = 10.0f;

/** Modified Bessel function I0 (power series; x <= 12 here, 40 terms are far more than enough). */
float besselI0(float x) {
    const double q = 0.25 * static_cast<double>(x) * x;
    double term = 1.0, sum = 1.0;
    for (int k = 1; k < 40 && term > 1e-12 * sum; ++k) { term *= q / (static_cast<double>(k) * k); sum += term; }
    return static_cast<float>(sum);
}

/**
 * Level modulation of +-D dB (D = depth * peak |m|) raises the mean power: for a sinusoidal m the
 * mean of 10^(D m / 10) is I0(D ln10 / 10). Dividing the gain by its square root keeps the average
 * loudness of the reverb when the generator is switched on (exact for sine-like waves, close for the others).
 */
float levelCompensation(float depthDb, float peak) {
    const float a = std::fabs(depthDb) * std::min(peak, 1.0f) * 0.2302585f; // ln(10) / 10
    return 1.0f / std::sqrt(besselI0(a));
}
} // namespace

void WaveModulator::prepare(double sampleRate, int block) {
    fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    maxBlock = std::max(1, block);
    for (auto* b : {&wetBuf, &shelfBuf, &widthBuf, &panLBuf, &panRBuf}) b->assign(static_cast<std::size_t>(maxBlock), 1.0f);
    const auto needed = static_cast<std::size_t>(kMaxDelayMs * 0.001 * fs) + 8;
    std::size_t size = 16;
    while (size < needed) size <<= 1;
    delayLine.assign(size, 0.0f);
    delayMask = size - 1;
    stageCoeff = 1.0f - std::exp(-1.0f / (kStageSmoothingS * static_cast<float>(fs)));
    delayFollowInv = 1.0f / (kDelaySlew * kDelayFollowS * static_cast<float>(fs));
    const float g = std::tan(kPi * std::min(kShelfHz, static_cast<float>(0.45 * fs)) / static_cast<float>(fs));
    shelfG1 = g / (1.0f + g);
    reset();
}

void WaveModulator::reset() {
    generator.reset(settings);
    depths = depthsTarget;
    active = settings.enabled;
    toNextControl = 0;
    mCurrent = mIncrement = mTargetLast = 0.0f;
    mPeak = 0.0f;
    wetGain = shelfGain = width = panL = panR = Stage{1.0f, 0.0f, 1.0f};
    delayTarget = delayNow = 0.0f;
    shelfStateL = shelfStateR = 0.0f;
    std::fill(delayLine.begin(), delayLine.end(), 0.0f);
    delayWrite = 0;
    chunkNeedsWet = false;
}

void WaveModulator::setSettings(const WaveSettings& s, const ModulationDepths& d) {
    settings = s;
    depthsTarget = d;
    depthsTarget.delayMs = std::clamp(d.delayMs, 0.0f, kMaxDelayMs);
    if (s.enabled) active = true;
}

bool WaveModulator::settledNeutral() const {
    if (settings.enabled) return false;
    for (const auto& src : generator.state().sources)
        if (src.gain > 1e-6f) return false;
    return std::fabs(mTargetLast) < 1e-6f && delayNow == 0.0f && delayTarget == 0.0f;
}

void WaveModulator::controlStep() {
    const float dtc = static_cast<float>(kControlInterval / fs);
    const float a = 1.0f - std::exp(-dtc / kDepthSmoothingS);
    depths.wetDb += (depthsTarget.wetDb - depths.wetDb) * a;
    depths.brightnessDb += (depthsTarget.brightnessDb - depths.brightnessDb) * a;
    depths.width += (depthsTarget.width - depths.width) * a;
    depths.pan += (depthsTarget.pan - depths.pan) * a;
    depths.delayMs += (depthsTarget.delayMs - depths.delayMs) * a;

    const float m = std::clamp(generator.step(settings, dtc), -1.0f, 1.0f);
    mTargetLast = m;
    if (history != nullptr) history->push(m);
    const float inv = 1.0f / static_cast<float>(kControlInterval);
    mIncrement = (m - mCurrent) * inv;

    auto aim = [inv](Stage& s, float target) { s.increment = (target - s.current) * inv; };
    // Switched off, the waves fade out: the compensation follows them back to 1 quickly (no step at the end).
    const float release = std::exp(-dtc / (settings.enabled ? kPeakReleaseS : kDepthSmoothingS));
    mPeak = std::max(std::fabs(m), mPeak * release);
    aim(wetGain, dbToGain(depths.wetDb * m) * levelCompensation(depths.wetDb, mPeak));
    aim(shelfGain, dbToGain(depths.brightnessDb * m));
    aim(width, std::clamp(1.0f + depths.width * m, 0.0f, 2.0f));
    const float p = std::clamp(depths.pan * m, -1.0f, 1.0f);
    if (p == 0.0f) {
        aim(panL, 1.0f);
        aim(panR, 1.0f);
    } else {
        const float angle = (p + 1.0f) * 0.25f * kPi;   // equal power, unity in the centre
        aim(panL, std::sqrt(2.0f) * std::cos(angle));
        aim(panR, std::sqrt(2.0f) * std::sin(angle));
    }
    // The delay returns to zero when the generator is switched off (never a fixed leftover delay).
    delayTarget = settings.enabled ? depths.delayMs * 0.5f * (1.0f + m) * static_cast<float>(0.001 * fs) : 0.0f;
    delayTarget = std::clamp(delayTarget, 0.0f, static_cast<float>(delayMask) - 4.0f);

    if (settledNeutral()) {
        // Back to neutral: snap the stages to exactly neutral values and stop processing.
        active = false;
        mCurrent = mIncrement = 0.0f;
        wetGain = shelfGain = width = panL = panR = Stage{1.0f, 0.0f, 1.0f};
    }
}

void WaveModulator::processInput(float* mono, int n) {
    chunkNeedsWet = active;
    n = std::min(n, maxBlock);
    if (!active) {
        // Keep the delay history current (the signal is not touched), so that switching on again
        // never reads old samples.
        for (int i = 0; i < n; ++i) delayLine[(delayWrite++) & delayMask] = mono[i];
        return;
    }
    for (int i = 0; i < n; ++i) {
        if (toNextControl <= 0) {
            controlStep();
            toNextControl = kControlInterval;
            if (!active) {
                // Neutral from here on: the rest of the chunk passes untouched.
                for (int j = i; j < n; ++j) {
                    wetBuf[static_cast<std::size_t>(j)] = shelfBuf[static_cast<std::size_t>(j)] = widthBuf[static_cast<std::size_t>(j)] = 1.0f;
                    panLBuf[static_cast<std::size_t>(j)] = panRBuf[static_cast<std::size_t>(j)] = 1.0f;
                    delayLine[(delayWrite++) & delayMask] = mono[j];
                }
                toNextControl = 0;
                return;
            }
        }
        --toNextControl;
        mCurrent += mIncrement;
        const auto k = static_cast<std::size_t>(i);
        float* out[] = {wetBuf.data(), shelfBuf.data(), widthBuf.data(), panLBuf.data(), panRBuf.data()};
        Stage* st[] = {&wetGain, &shelfGain, &width, &panL, &panR};
        for (int j = 0; j < 5; ++j) {
            st[j]->current += st[j]->increment;
            st[j]->smoothed += (st[j]->current - st[j]->smoothed) * stageCoeff;
            out[j][k] = st[j]->smoothed;
        }

        // Modulated delay of the reverb input (slew-limited, so the pitch never wobbles by more than 10 %).
        // Smooth rate limit: rate = limit * tanh(error / (limit * tau)). Linear (one-pole) for small
        // errors, saturating smoothly at the limit, so the pitch never jumps (no kinks in the sound).
        const float diff = delayTarget - delayNow;
        if (std::fabs(diff) < 1e-4f) delayNow = delayTarget;
        else delayNow += kDelaySlew * std::tanh(diff * delayFollowInv);
        if (delayNow < 1e-4f && delayTarget == 0.0f) delayNow = 0.0f;
        delayLine[delayWrite & delayMask] = mono[i];
        if (delayNow > 0.0f) {
            const auto whole = static_cast<std::size_t>(delayNow);
            const float frac = delayNow - static_cast<float>(whole);
            auto at = [this](std::size_t back) { return delayLine[(delayWrite - back) & delayMask]; };
            if (whole == 0) {
                mono[i] = at(0) + frac * (at(1) - at(0));   // linear between the newest two samples
            } else {
                // 4-point Hermite (Catmull-Rom); equals the linear case at the d = 1 boundary.
                const float xm1 = at(whole - 1), x0 = at(whole), x1 = at(whole + 1), x2 = at(whole + 2);
                const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2,
                            c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
                mono[i] = ((c3 * frac + c2) * frac + c1) * frac + x0;
            }
        }
        ++delayWrite;
    }
}

void WaveModulator::processWet(float* left, float* right, int n) {
    n = std::min(n, maxBlock);
    if (!chunkNeedsWet) {
        // Off: the signal is not touched; only the colour filter follows it, so switching on starts
        // from a settled filter.
        for (int i = 0; i < n; ++i) {
            const float vl = (left[i] - shelfStateL) * shelfG1;
            shelfStateL += 2.0f * vl;
            const float vr = (right[i] - shelfStateR) * shelfG1;
            shelfStateR += 2.0f * vr;
        }
        return;
    }
    chunkNeedsWet = false;
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<std::size_t>(i);
        float l = left[i], r = right[i];
        // Colour: y = x + (G - 1) * highpass(x), first-order TPT filter (stable under any modulation).
        {
            const float g1 = shelfBuf[k] - 1.0f;
            float v = (l - shelfStateL) * shelfG1;
            float lp = v + shelfStateL;
            shelfStateL = lp + v;
            l += g1 * (l - lp);
            v = (r - shelfStateR) * shelfG1;
            lp = v + shelfStateR;
            shelfStateR = lp + v;
            r += g1 * (r - lp);
        }
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * widthBuf[k];
        const float g = wetBuf[k];
        left[i] = g * panLBuf[k] * (mid + side);
        right[i] = g * panRBuf[k] * (mid - side);
    }
}

ModulationReadout WaveModulator::readout() const {
    ModulationReadout r;
    r.m = mCurrent;
    r.wetDb = 20.0f * std::log10(std::max(wetGain.current, 1e-6f));
    r.brightnessDb = 20.0f * std::log10(std::max(shelfGain.current, 1e-6f));
    r.width = width.current;
    // Position back from the equal-power gains: angle = atan2(gR, gL).
    r.pan = std::clamp(std::atan2(panR.current, panL.current) / (0.25f * kPi) - 1.0f, -1.0f, 1.0f);
    r.delayMs = delayNow / static_cast<float>(0.001 * fs);
    return r;
}

} // namespace space::modulation
