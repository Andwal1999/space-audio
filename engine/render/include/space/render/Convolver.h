#pragma once
#include "space/render/FFTPlan.h"
#include <complex>
#include <memory>
#include <vector>

namespace space::render {

/**
 * Zero-latency mono convolution for long impulse responses (real-time safe after construction).
 *
 * Three stages, each covering a part of the IR:
 *  1. direct FIR for the first B taps (no latency),
 *  2. uniformly partitioned FFT convolution with partition B for taps [B, T) (computed at every B boundary),
 *  3. uniformly partitioned FFT convolution with partition P for taps [T, end), T = 2P. Its multiply-
 *     accumulate work is spread evenly over the P/B sub-blocks so there is no CPU spike.
 * Construction allocates; process() never allocates or locks.
 */
class Convolver {
public:
    Convolver(const std::vector<float>& ir, int headBlock = 128, int tailBlock = 4096);

    /** Process n samples. in and out may alias. */
    void process(const float* in, float* out, int n);
    void reset();
    std::size_t irLength() const { return irLen; }

private:
    struct Partitioned {
        int block = 0;                                   // partition size B
        std::unique_ptr<FFTPlan> plan;                   // size 2B
        std::vector<std::vector<std::complex<float>>> H; // IR partitions (bins 0..B)
        std::vector<std::vector<std::complex<float>>> X; // frequency-domain delay line (ring)
        int xHead = 0;
        std::vector<std::complex<float>> acc, scratch;   // 2B bins
        std::vector<float> time;                         // 2B samples
        void init(const std::vector<float>& ir, std::size_t from, std::size_t to, int b);
        bool empty() const { return H.empty(); }
        void pushInput(const float* last2B);             // FFT of the newest 2B input samples into the FDL
        void accumulate(int first, int count);           // acc += sum X[k] * H[k] for partitions [first, first+count)
        void finish(float* outB);                        // IFFT of acc, take the last B samples, clear acc
    };

    std::size_t irLen;
    int B, P;
    std::vector<float> fir;          // first B taps
    std::vector<float> history;      // last B input samples for the FIR (ring)
    int histPos = 0;

    Partitioned head, tail;
    std::vector<float> inHead;       // 2B input window for the head
    std::vector<float> inTail;       // 2P input window for the tail
    std::vector<float> outHead;      // B samples of head output for the current block
    std::vector<float> outTail;      // P samples of tail output for the current tail block
    std::vector<float> nextTail;     // tail output computed during this tail block, played in the next
    int posB = 0;                    // position inside the current head block
    int posP = 0;                    // position inside the current tail block
    int tailStep = 0;                // which slice of tail partitions to accumulate next
};

/**
 * Stereo (or N-channel) convolution set with a click-free crossfade to a new IR set.
 * The audio thread owns it. New sets are built elsewhere and handed over by pointer.
 */
struct ConvolverSet {
    std::vector<std::unique_ptr<Convolver>> channels; // one per output channel
    bool silent = false;                              // vacuum: the simulated path produces nothing
};

} // namespace space::render
