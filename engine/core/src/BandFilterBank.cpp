#include "space/core/BandFilterBank.h"
#include "space/core/Constants.h"
#include "space/core/FFT.h"
#include <cmath>
#include <complex>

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

static std::vector<std::complex<double>> spectrum(const std::vector<double>& x, std::size_t n) {
    std::vector<std::complex<double>> X(n);
    for (std::size_t i = 0; i < x.size(); ++i) X[i] = x[i];
    fft(X, false);
    return X;
}

static std::vector<double> applyMask(const std::vector<std::complex<double>>& X, std::size_t b,
                                     double sampleRate, std::size_t outLen, double w) {
    const std::size_t n = X.size();
    std::vector<std::complex<double>> Y(n);
    for (std::size_t k = 0; k <= n / 2; ++k) {
        const double f = static_cast<double>(k) * sampleRate / static_cast<double>(n);
        const double g = BandFilterBank::maskGain(b, f, w);
        Y[k] = X[k] * g;
        if (k != 0 && k != n / 2) Y[n - k] = X[n - k] * g;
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

double BandFilterBank::whiteNoiseEnergyFraction(std::size_t b, double sampleRate, double w) {
    const int n = 1 << 16;
    double num = 0;
    for (int k = 0; k < n; ++k) {
        const double f = 0.5 * sampleRate * (k + 0.5) / n;
        const double g = maskGain(b, f, w);
        num += g * g;
    }
    return num / n;
}

} // namespace space
