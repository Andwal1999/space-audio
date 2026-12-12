#include "space/core/BandFilterBank.h"
#include "space/core/Constants.h"
#include "space/core/FFT.h"
#include <cmath>
#include <algorithm>
#include <complex>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>

namespace space {

double BandFilterBank::maskGain(std::size_t b, double f, double w) {
    // Position on a log2 axis where band b sits at integer (b - 4), 1 kHz at 0.
    const double centre = static_cast<double>(b) - 4.0;
    const double x = (f <= 0.0) ? -1e9 : std::log2(f / 1000.0);
    double d = x - centre;
    if (b == 0 && d < 0.0) return 1.0;                 // lowest band extends down to DC
    if (b == kNumBands - 1 && d > 0.0) return 1.0;     // highest band extends up to Nyquist
    d = std::abs(d);
    const double inner = 0.5 - 0.5 * w, outer = 0.5 + 0.5 * w;
    if (d <= inner) return 1.0;
    if (d >= outer) return 0.0;
    const double c = std::cos(0.5 * constants::pi * (d - inner) / w);
    return c * c;
}

// Mask gains per FFT bin, cached per (size, sample rate, width): computing them costs as much as an FFT.
static std::shared_ptr<const std::array<std::vector<double>, kNumBands>> masks(std::size_t n, double fs, double w) {
    static std::mutex mutex;
    static std::map<std::tuple<std::size_t, double, double>, std::shared_ptr<const std::array<std::vector<double>, kNumBands>>> cache;
    const std::lock_guard<std::mutex> lock(mutex);
    auto& slot = cache[{n, fs, w}];
    if (!slot) {
        auto m = std::make_shared<std::array<std::vector<double>, kNumBands>>();
        for (std::size_t b = 0; b < kNumBands; ++b) {
            (*m)[b].resize(n / 2 + 1);
            for (std::size_t k = 0; k <= n / 2; ++k)
                (*m)[b][k] = BandFilterBank::maskGain(b, static_cast<double>(k) * fs / static_cast<double>(n), w);
        }
        slot = std::move(m);
    }
    return slot;
}

static std::vector<std::complex<double>> spectrum(const std::vector<double>& x, std::size_t n) {
    std::vector<std::complex<double>> X(n);
    for (std::size_t i = 0; i < x.size(); ++i) X[i] = x[i];
    fft(X, false);
    return X;
}

static std::vector<double> applyMask(const std::vector<std::complex<double>>& X, std::size_t b,
                                     double sampleRate, std::size_t outLen, double w) {
    const std::size_t n = X.size();
    const auto m = masks(n, sampleRate, w);
    const auto& g = (*m)[b];
    std::vector<std::complex<double>> Y(n);
    for (std::size_t k = 0; k <= n / 2; ++k) {
        Y[k] = X[k] * g[k];
        if (k != 0 && k != n / 2) Y[n - k] = X[n - k] * g[k];
    }
    fft(Y, true);
    std::vector<double> y(outLen);
    for (std::size_t i = 0; i < outLen; ++i) y[i] = Y[i].real();
    return y;
}

// Zero-phase filtering is non-causal: ringing before t=0 would wrap to the end of the
// buffer. Padding to >= 2x length keeps that ringing in the discarded tail region.
static std::size_t paddedSize(std::size_t len) { return nextPowerOfTwo(2 * len + 1); }

std::array<std::vector<double>, kNumBands> BandFilterBank::split(const std::vector<double>& x, double sampleRate, double w) {
    std::array<std::vector<double>, kNumBands> out;
    const auto X = spectrum(x, paddedSize(x.size()));
    for (std::size_t b = 0; b < kNumBands; ++b) out[b] = applyMask(X, b, sampleRate, x.size(), w);
    return out;
}

std::vector<double> BandFilterBank::filterBand(const std::vector<double>& x, std::size_t b, double sampleRate, double w) {
    const auto X = spectrum(x, paddedSize(x.size()));
    return applyMask(X, b, sampleRate, x.size(), w);
}

std::vector<double> BandFilterBank::combineBands(const std::array<std::vector<double>, kNumBands>& perBand,
                                                 double sampleRate, double w) {
    std::size_t len = 0;
    for (const auto& x : perBand) len = std::max(len, x.size());
    std::vector<double> y(len, 0.0);
    if (len == 0) return y;
    const std::size_t n = paddedSize(len);
    const auto m = masks(n, sampleRate, w);
    std::vector<std::complex<double>> sum(n);
    bool any = false;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        if (perBand[b].empty()) continue;
        const auto X = spectrum(perBand[b], n);
        const auto& g = (*m)[b];
        for (std::size_t k = 0; k <= n / 2; ++k) {
            sum[k] += X[k] * g[k];
            if (k != 0 && k != n / 2) sum[n - k] += X[n - k] * g[k];
        }
        any = true;
    }
    if (!any) return y;
    fft(sum, true);
    for (std::size_t i = 0; i < len; ++i) y[i] = sum[i].real();
    return y;
}

double BandFilterBank::whiteNoiseEnergyFraction(std::size_t b, double sampleRate, double w) {
    static std::mutex mutex;
    static std::map<std::tuple<std::size_t, double, double>, double> cache;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (auto it = cache.find({b, sampleRate, w}); it != cache.end()) return it->second;
    }
    const int n = 1 << 16;
    double num = 0;
    for (int k = 0; k < n; ++k) {
        const double f = 0.5 * sampleRate * (k + 0.5) / n;
        const double g = maskGain(b, f, w);
        num += g * g;
    }
    const std::lock_guard<std::mutex> lock(mutex);
    cache[{b, sampleRate, w}] = num / n;
    return num / n;
}

} // namespace space
