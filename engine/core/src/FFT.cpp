#include "space/core/FFT.h"
#include "space/core/Constants.h"
#include <cmath>
#include <utility>

namespace space {

std::size_t nextPowerOfTwo(std::size_t n) {
    std::size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

void fft(std::vector<std::complex<double>>& a, bool inverse) {
    const std::size_t n = a.size();
    if (n < 2) return;
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2.0 * constants::pi / static_cast<double>(len) * (inverse ? 1.0 : -1.0);
        const std::size_t half = len / 2;
        // Twiddles computed directly per stage to limit accumulated rounding error.
        std::vector<std::complex<double>> tw(half);
        for (std::size_t k = 0; k < half; ++k) {
            const double a2 = ang * static_cast<double>(k);
            tw[k] = {std::cos(a2), std::sin(a2)};
        }
        for (std::size_t i = 0; i < n; i += len) {
            for (std::size_t k = 0; k < half; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + half] * tw[k];
                a[i + k] = u + v;
                a[i + k + half] = u - v;
            }
        }
    }
    if (inverse) {
        const double s = 1.0 / static_cast<double>(n);
        for (auto& v : a) v *= s;
    }
}

std::vector<double> convolve(const std::vector<double>& x, const std::vector<double>& h) {
    if (x.empty() || h.empty()) return {};
    const std::size_t outLen = x.size() + h.size() - 1;
    const std::size_t n = nextPowerOfTwo(outLen);
    std::vector<std::complex<double>> A(n), B(n);
    for (std::size_t i = 0; i < x.size(); ++i) A[i] = x[i];
    for (std::size_t i = 0; i < h.size(); ++i) B[i] = h[i];
    fft(A, false);
    fft(B, false);
    for (std::size_t i = 0; i < n; ++i) A[i] *= B[i];
    fft(A, true);
    std::vector<double> y(outLen);
    for (std::size_t i = 0; i < outLen; ++i) y[i] = A[i].real();
    return y;
}

} // namespace space
