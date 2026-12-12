#pragma once
#include <complex>
#include <cstddef>
#include <vector>

namespace space::render {

/**
 * Precomputed radix-2 complex FFT in single precision. All memory is allocated in the
 * constructor; no member function allocates, so all are safe on the audio thread.
 *
 * Besides the one-shot transforms, the butterflies can be run in small resumable steps
 * (Cursor + runButterflies) so a large transform can be spread over many audio callbacks.
 */
class FFTPlan {
public:
    explicit FFTPlan(std::size_t size);
    std::size_t size() const { return n; }
    std::size_t log2Size() const { return bits; }

    /** Forward transform of a real signal: x has `size()` real samples, X gets size() bins. */
    void forwardReal(const float* x, std::complex<float>* X) const;
    /** Inverse transform to a real signal (scaled by 1/N). X is overwritten. */
    void inverseReal(std::complex<float>* X, float* x) const;

    /** Bit-reversed index of i (the input permutation of the iterative transform). */
    std::size_t bitReversed(std::size_t i) const { return bitrev[i]; }

    /** Position inside the butterfly passes of one transform. */
    struct Cursor {
        std::size_t len = 2, i = 0, k = 0;
        bool done(std::size_t n) const { return len > n; }
    };
    /**
     * Run at most `budget` butterflies of a transform whose input is already in bit-reversed
     * order, continuing from `c`. Returns the number of butterflies run (less than budget only
     * when the transform is complete). (n/2)*log2(n) butterflies make one transform.
     */
    std::size_t runButterflies(std::complex<float>* a, bool inverse, Cursor& c, std::size_t budget) const;

private:
    void transform(std::complex<float>* a, bool inverse) const;
    std::size_t n, bits = 0;
    std::vector<std::size_t> bitrev;
    std::vector<std::complex<float>> twiddle; // e^{-2 pi i k / n}, k < n/2
};

} // namespace space::render
