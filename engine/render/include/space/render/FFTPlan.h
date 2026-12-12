#pragma once
#include <complex>
#include <cstddef>
#include <vector>

namespace space::render {

/**
 * Precomputed radix-2 complex FFT in single precision. All memory is allocated in the
 * constructor; forward()/inverse() never allocate, so they are safe on the audio thread.
 */
class FFTPlan {
public:
    explicit FFTPlan(std::size_t size);
    std::size_t size() const { return n; }

    /** In-place forward transform of a real signal: x has `size()` real samples, X gets size() bins. */
    void forwardReal(const float* x, std::complex<float>* X) const;
    /** In-place inverse transform to a real signal (scaled by 1/N). X is overwritten. */
    void inverseReal(std::complex<float>* X, float* x) const;

private:
    void transform(std::complex<float>* a, bool inverse) const;
    std::size_t n;
    std::vector<std::size_t> bitrev;
    std::vector<std::complex<float>> twiddle; // e^{-2 pi i k / n}, k < n/2
};

} // namespace space::render
