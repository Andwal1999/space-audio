#include "space/core/FFT.h"
#include "space/core/Constants.h"
#include "pocketfft_hdronly.h"
#include <cmath>
#include <algorithm>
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

std::vector<std::complex<double>> realFft(const std::vector<double>& x, std::size_t n) {
    std::vector<double> in(n, 0.0);
    std::copy(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(std::min(n, x.size())), in.begin());
    std::vector<std::complex<double>> X(n / 2 + 1);
    if (n < 2) { if (n == 1) X[0] = in[0]; return X; }
    const pocketfft::shape_t shape{n};
    const pocketfft::stride_t sIn{static_cast<std::ptrdiff_t>(sizeof(double))};
    const pocketfft::stride_t sOut{static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))};
    pocketfft::r2c(shape, sIn, sOut, std::size_t{0}, true, in.data(), X.data(), 1.0);
    return X;
}

std::vector<double> realInverseFft(std::vector<std::complex<double>>& X, std::size_t n, std::size_t outLen) {
    std::vector<double> y(n, 0.0);
    if (n >= 2) {
        const pocketfft::shape_t shape{n};
        const pocketfft::stride_t sIn{static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))};
        const pocketfft::stride_t sOut{static_cast<std::ptrdiff_t>(sizeof(double))};
        pocketfft::c2r(shape, sIn, sOut, std::size_t{0}, false, X.data(), y.data(), 1.0 / static_cast<double>(n));
    } else if (n == 1) {
        y[0] = X[0].real();
    }
    y.resize(std::min(outLen, n));
    y.resize(outLen, 0.0);
    return y;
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
