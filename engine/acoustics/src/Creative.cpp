#include "space/acoustics/Creative.h"
#include "space/acoustics/Scene.h"
#include "space/acoustics/RayTracer.h"
#include "space/core/Constants.h"
#include <algorithm>
#include <cmath>

namespace space {

bool CreativeSettings::active() const {
    if (!enabled) return false;
    return roomScale != 1.0 || decayStretch != 1.0 || absorptionScale != 1.0 || absorptionTilt != 0.0 ||
           reflectionDensity != 1.0 || speedOfSoundScale != 1.0 || mediumAbsorptionScale != 1.0 ||
           irStretch != 1.0 || freeze;
}

namespace creative {

void applyGeometry(SceneDesc& scene, const CreativeSettings& c) {
    if (!c.enabled || c.roomScale == 1.0) return;
    const double s = std::clamp(c.roomScale, 0.01, 100.0);
    scene.room.size = scene.room.size * s;
    scene.source.position = scene.source.position * s;
    if (scene.receivers.empty()) return;
    // The listener moves with the room, but a microphone array keeps its own size (an AB pair
    // stays 40 cm wide in a 500 m hall), kept inside the room.
    Vec3 centre{0.0, 0.0, 0.0};
    for (const auto& r : scene.receivers) centre = centre + r.position;
    centre = centre * (1.0 / static_cast<double>(scene.receivers.size()));
    const Vec3 L = scene.room.size;
    for (auto& r : scene.receivers) {
        const Vec3 p = centre * s + (r.position - centre);
        r.position = {std::clamp(p.x, 0.01 * L.x, 0.99 * L.x), std::clamp(p.y, 0.01 * L.y, 0.99 * L.y), std::clamp(p.z, 0.01 * L.z, 0.99 * L.z)};
    }
}

void applyMedium(MediumProperties& m, const CreativeSettings& c) {
    if (!c.enabled || !m.propagates) return;
    const double cs = std::clamp(c.speedOfSoundScale, 0.01, 100.0);
    if (cs != 1.0) {
        m.speedOfSound.value *= cs;
        m.speedOfSound.confidence = Confidence::Estimated;
    }
    const double a = std::max(0.0, c.mediumAbsorptionScale) / std::clamp(c.decayStretch, 0.01, 100.0);
    if (a != 1.0) {
        for (auto& v : m.attenuationDbPerM) v *= a;
        m.attenuationScale *= a;
    }
}

void applySurfaces(ShoeboxRoom& room, const CreativeSettings& c) {
    if (!c.enabled) return;
    const double exponent = 1.0 / std::clamp(c.decayStretch, 0.01, 100.0);
    if (c.absorptionScale == 1.0 && c.absorptionTilt == 0.0 && exponent == 1.0) return;
    BandArray scale{};
    for (std::size_t b = 0; b < kNumBands; ++b)
        scale[b] = std::max(0.0, c.absorptionScale) * std::pow(4.0, std::clamp(c.absorptionTilt, -1.0, 1.0) * (static_cast<double>(b) - 4.0) / 4.0);
    for (auto& s : room.surfaces) {
        s.creativeScale = scale;
        s.creativeExponent = exponent;
        s.creativeTransform = true;
        for (std::size_t b = 0; b < kNumBands; ++b) s.absorption[b] = s.creativeAlpha(b, s.absorption[b]);
    }
}

void freezeHistogram(EnergyHistogram& h, double freezeTimeS) {
    if (h.bins.empty() || h.binWidthS <= 0.0) return;
    const double w = h.binWidthS;
    const auto total = static_cast<std::size_t>(std::ceil(kFreezeLengthS / w));
    const auto at = std::min(static_cast<std::size_t>(std::max(0.0, freezeTimeS) / w), h.bins.size() - 1);
    // Level and colour of the diffuse field around the freeze moment (+-25 ms window).
    const auto half = std::max<std::size_t>(1, static_cast<std::size_t>(0.025 / w));
    const std::size_t lo = at > half ? at - half : 0, hi = std::min(h.bins.size(), at + half + 1);
    BandArray held{};
    for (std::size_t i = lo; i < hi; ++i)
        for (std::size_t b = 0; b < kNumBands; ++b) held[b] += h.bins[i][b];
    for (auto& v : held) v /= static_cast<double>(hi - lo);
    h.bins.resize(std::max(total, h.bins.size()), BandArray{});
    h.bins.resize(total);
    const auto fadeStart = static_cast<std::size_t>((kFreezeLengthS - kFreezeFadeS) / w);
    for (std::size_t i = at; i < total; ++i) {
        double g = 1.0;
        if (i >= fadeStart) {
            const double x = static_cast<double>(i - fadeStart) / static_cast<double>(total - fadeStart);
            g = 0.5 + 0.5 * std::cos(constants::pi * x); // energy fade
        }
        for (std::size_t b = 0; b < kNumBands; ++b) h.bins[i][b] = held[b] * g;
    }
}

std::vector<double> stretch(const std::vector<double>& x, double k, std::size_t maxSamples) {
    if (x.empty() || k == 1.0) {
        std::vector<double> y(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(std::min(x.size(), maxSamples)));
        return y;
    }
    k = std::clamp(k, 0.05, 20.0);
    const auto n = std::min(maxSamples, static_cast<std::size_t>(std::ceil(static_cast<double>(x.size()) * k)));
    std::vector<double> y(n, 0.0);
    // y[m] = sum_j x[j] h(m / k - j). For k < 1 the input is low-passed at k * Nyquist (anti-aliasing).
    const double cutoff = std::min(1.0, k);
    const int zeroCrossings = 16;
    const double halfWidth = zeroCrossings / cutoff; // input samples on each side
    const double norm = cutoff / std::sqrt(k);       // unit DC gain of the kernel, energy kept
    const auto nx = static_cast<long long>(x.size());
    for (std::size_t m = 0; m < n; ++m) {
        const double t = static_cast<double>(m) / k;
        const long long j0 = std::max(0LL, static_cast<long long>(std::ceil(t - halfWidth)));
        const long long j1 = std::min(nx - 1, static_cast<long long>(std::floor(t + halfWidth)));
        double acc = 0.0;
        for (long long j = j0; j <= j1; ++j) {
            const double d = t - static_cast<double>(j);
            const double a = constants::pi * cutoff * d;
            const double sinc = std::abs(a) < 1e-12 ? 1.0 : std::sin(a) / a;
            const double wv = 0.5 + 0.5 * std::cos(constants::pi * d / halfWidth); // Hann window
            acc += x[static_cast<std::size_t>(j)] * sinc * wv;
        }
        y[m] = acc * norm;
    }
    // Cut at the IR limit: 50 ms fade so the truncation does not click.
    if (n < static_cast<std::size_t>(std::ceil(static_cast<double>(x.size()) * k))) {
        const std::size_t fade = std::min<std::size_t>(n, 2400);
        for (std::size_t i = 0; i < fade; ++i) y[n - 1 - i] *= static_cast<double>(i) / static_cast<double>(fade);
    }
    return y;
}

} // namespace creative
} // namespace space
