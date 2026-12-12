#include "space/render/FFTPlan.h"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace space::render {

FFTPlan::FFTPlan(std::size_t size) : n(size), bitrev(size), twiddle(size / 2) {
    if (n < 2 || (n & (n - 1)) != 0) throw std::invalid_argument("FFT size must be a power of two");
    std::size_t bits = 0;
    while ((std::size_t(1) << bits) < n) ++bits;
    for (std::size_t i = 0; i < n; ++i) {
        std::size_t r = 0;
        for (std::size_t b = 0; b < bits; ++b) if (i & (std::size_t(1) << b)) r |= std::size_t(1) << (bits - 1 - b);
        bitrev[i] = r;
    }
    for (std::size_t k = 0; k < n / 2; ++k) {
        const double a = -2.0 * 3.14159265358979323846 * static_cast<double>(k) / static_cast<double>(n);
        twiddle[k] = {static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a))};
    }
}

void FFTPlan::transform(std::complex<float>* a, bool inverse) const {
    for (std::size_t i = 0; i < n; ++i) if (i < bitrev[i]) std::swap(a[i], a[bitrev[i]]);
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const std::size_t half = len / 2, step = n / len;
        for (std::size_t i = 0; i < n; i += len)
            for (std::size_t k = 0; k < half; ++k) {
                const float wr = twiddle[k * step].real(), wi = inverse ? -twiddle[k * step].imag() : twiddle[k * step].imag();
                const float xr = a[i + k + half].real(), xi = a[i + k + half].imag();
                const std::complex<float> v{xr * wr - xi * wi, xr * wi + xi * wr}; // no __mulsc3
                const auto u = a[i + k];
                a[i + k] = u + v;
                a[i + k + half] = u - v;
            }
    }
}

void FFTPlan::forwardReal(const float* x, std::complex<float>* X) const {
    for (std::size_t i = 0; i < n; ++i) X[i] = {x[i], 0.0f};
    transform(X, false);
}

void FFTPlan::inverseReal(std::complex<float>* X, float* x) const {
    transform(X, true);
    const float s = 1.0f / static_cast<float>(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = X[i].real() * s;
}

} // namespace space::render
