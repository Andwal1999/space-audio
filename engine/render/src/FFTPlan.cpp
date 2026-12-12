#include "space/render/FFTPlan.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace space::render {

FFTPlan::FFTPlan(std::size_t size) : n(size), bitrev(size), twiddle(size / 2) {
    if (n < 2 || (n & (n - 1)) != 0) throw std::invalid_argument("FFT size must be a power of two");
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

std::size_t FFTPlan::runButterflies(std::complex<float>* a, bool inverse, Cursor& c, std::size_t budget) const {
    std::size_t done = 0;
    while (done < budget && c.len <= n) {
        const std::size_t half = c.len / 2, step = n / c.len;
        const std::size_t kEnd = std::min(half, c.k + (budget - done));
        std::complex<float>* lo = a + c.i;
        std::complex<float>* hi = lo + half;
        for (std::size_t k = c.k; k < kEnd; ++k) {
            const float wr = twiddle[k * step].real(), wi = inverse ? -twiddle[k * step].imag() : twiddle[k * step].imag();
            const float xr = hi[k].real(), xi = hi[k].imag();
            const std::complex<float> v{xr * wr - xi * wi, xr * wi + xi * wr}; // no __mulsc3
            const auto u = lo[k];
            lo[k] = u + v;
            hi[k] = u - v;
        }
        done += kEnd - c.k;
        c.k = kEnd;
        if (c.k == half) {
            c.k = 0;
            c.i += c.len;
            if (c.i >= n) { c.i = 0; c.len <<= 1; }
        }
    }
    return done;
}

void FFTPlan::transform(std::complex<float>* a, bool inverse) const {
    for (std::size_t i = 0; i < n; ++i) if (i < bitrev[i]) std::swap(a[i], a[bitrev[i]]);
    Cursor c;
    runButterflies(a, inverse, c, static_cast<std::size_t>(-1));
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
