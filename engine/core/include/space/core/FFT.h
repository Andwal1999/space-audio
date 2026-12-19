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

/**
 * Real-input FFT: x zero-padded to n points (n even), returns the n/2 + 1 non-negative frequency bins.
 * Same values as the complex FFT of the padded signal, at about half its cost.
 */
std::vector<std::complex<double>> realFft(const std::vector<double>& x, std::size_t n);
/** Inverse of realFft: n/2 + 1 bins of a real signal of n points; returns its first outLen samples. */
std::vector<double> realInverseFft(std::vector<std::complex<double>>& X, std::size_t n, std::size_t outLen);

/** Linear convolution of two real signals via FFT. */
std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b);

} // namespace space
