#pragma once
#include "space/render/FFTPlan.h"
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

namespace space::render {

/**
 * Zero-latency mono convolution for long impulse responses (real-time safe after construction).
 *
 * The IR is split into stages of growing partition size (non-uniform partitioned convolution):
 *  1. direct FIR for the first B taps (no latency),
 *  2. uniformly partitioned FFT convolution with partition B for taps [B, 2048), computed at every
 *     B boundary (small: two FFTs of 2B and a short multiply-accumulate),
 *  3. "spread" stages with partition S = 1024, 8192, ... (at most maxBlock) for taps [2 S, 2 S_next).
 *     A spread stage has S samples of slack between the end of its input window and the first
 *     output sample it contributes to. All of its work for one window (forward FFT, multiply-
 *     accumulate of every partition, inverse FFT) is cut into small steps and an equal share runs
 *     every kTick samples, so the cost per audio callback is flat: no block pays for a large FFT.
 * Construction allocates; process() and prime() never allocate or lock.
 */
class Convolver {
public:
    /**
     * headBlock B (power of two >= 16); maxBlock (power of two >= B): the largest partition. After the
     * input stops, round-off residue can last up to irLength() + 2 * maxBlock samples.
     */
    Convolver(const std::vector<float>& ir, int headBlock = 128, int maxBlock = kDefaultMaxBlock);
    ~Convolver();

    /** Process n samples. in and out may alias. */
    void process(const float* in, float* out, int n);
    void reset();
    std::size_t irLength() const { return irLen; }

    /**
     * Feed past input so that the next process() call continues as if this convolver had been
     * running all along (used before a crossfade to a new IR: without the input history the new
     * IR would start from silence and replay the input's onset as a click in every reflection).
     * Older samples only fill the frequency-domain delay lines (cheap); the last primeFullLength()
     * samples run through the normal path. Output is discarded. Call on a fresh or reset convolver.
     */
    void prime(const float* in, std::size_t n);
    /** Number of past input samples that fully determine the state (IR length + pipeline). */
    std::size_t primeLength() const;

    static constexpr int kDefaultMaxBlock = 32768;
    /** Smallest processing step of the spread stages (samples). */
    static constexpr int kTick = 32;

private:
    struct Head {
        int block = 0;
        std::unique_ptr<FFTPlan> plan;
        std::vector<std::vector<std::complex<float>>> H, X;
        int xHead = 0;
        std::vector<std::complex<float>> acc, scratch;
        std::vector<float> time;
        void init(const std::vector<float>& ir, std::size_t from, std::size_t to, int b);
        bool empty() const { return H.empty(); }
        void pushInput(const float* last2B);
        void computeOutput(float* outB);
    };
    struct Spread;

    void runSegment(const float* in, float* out, int len, bool light);
    std::size_t primeFullLength() const;

    std::size_t irLen;
    int B;
    std::vector<float> fir, history;
    int histPos = 0;
    Head head;
    std::vector<float> inHead, outHead;
    int posB = 0;
    std::vector<std::unique_ptr<Spread>> stages;
    std::uint64_t clock = 0; // samples processed since construction / reset (tick phase)
};

/**
 * Stereo (or N-channel) convolution set with a click-free crossfade to a new IR set.
 * The audio thread owns it. New sets are built elsewhere and handed over by pointer.
 */
struct ConvolverSet {
    std::vector<std::unique_ptr<Convolver>> channels; // one per output channel
    bool silent = false;                              // vacuum: the simulated path produces nothing
    /** Absolute input sample index up to which the channels have been fed (prime()), or -1 = never fed. */
    std::int64_t fedUpTo = -1;
    /**
     * Hand-over as a spill-over (a new space was loaded): the old set keeps ringing out with its input faded
     * to zero, this one starts from the switch with its input faded in. Set by the plug-in's worker.
     */
    bool spillover = false;
    /** First sample of the impulse responses that is not silent (the direct sound's time of flight). */
    std::int64_t onsetSamples = 0;
};

} // namespace space::render
