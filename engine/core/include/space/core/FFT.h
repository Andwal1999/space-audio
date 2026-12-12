#pragma once
#include <complex>
#include <cstddef>
#include <vector>

namespace space {

/** Smallest power of two >= n. */
std::size_t nextPowerOfTwo(std::size_t n);

/**
 * In-place iterative radix-2 complex FFT (double precision). Offline use only
 * (IR synthesis and analysis); the real-time convolver gets its own FFT in stage 2b.
 */
void fft(std::vector<std::complex<double>>& data, bool inverse);

/** Linear convolution of two real signals via FFT. */
std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b);

} // namespace space
