#include "space/core/FFT.h"
#include "space/core/Constants.h"
#include "pocketfft_hdronly.h"
#include <cmath>
#include <utility>

namespace space {

std::size_t nextPowerOfTwo(std::size_t n) {
    std::size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

void fft(std::vector<std::complex<double>>& a, bool inverse) {
    // pocketfft (BSD-3-Clause, third_party/pocketfft): mixed-radix, cache-friendly, plan cache built in.
    const std::size_t n = a.size();
    if (n < 2) return;
    const pocketfft::shape_t shape{n};
    const pocketfft::stride_t stride{static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))};
    const pocketfft::shape_t axes{0};
    pocketfft::c2c(shape, stride, stride, axes, !inverse, a.data(), a.data(), inverse ? 1.0 / static_cast<double>(n) : 1.0);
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
    for (std::size_t i = 0; i < n; ++i)
        A[i] = {A[i].real() * B[i].real() - A[i].imag() * B[i].imag(), A[i].real() * B[i].imag() + A[i].imag() * B[i].real()};
    fft(A, true);
    std::vector<double> y(outLen);
    for (std::size_t i = 0; i < outLen; ++i) y[i] = A[i].real();
    return y;
}

} // namespace space
