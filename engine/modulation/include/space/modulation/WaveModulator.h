#pragma once
#include "space/modulation/WaveField.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace space::modulation {

class FloatHistory;

/**
 * How strongly the wave signal m (-1..1) moves each real-time reverb parameter. Zero = no effect.
 * Only parameters that act after (or right before) the convolution are modulated: they change
 * continuously, sample by sample, with no new simulation and no impulse-response switch.
 */
struct ModulationDepths {
    float wetDb = 0.0f;         ///< -24..24 dB: reverb level  = Wet + wetDb * m
    float brightnessDb = 0.0f;  ///< -12..12 dB: high shelf (1st order, 1.5 kHz) on the reverb
    float width = 0.0f;         ///< -1..1: stereo width of the reverb = 1 + width * m (0..2)
    float pan = 0.0f;           ///< -1..1: position of the reverb = pan * m (equal power)
    float delayMs = 0.0f;       ///< 0..50 ms: extra delay before the reverb = delayMs * (1 + m) / 2
};

/** Values of the modulated stages at one moment (for the editor's meters). */
struct ModulationReadout {
    float m = 0.0f, wetDb = 0.0f, brightnessDb = 0.0f, width = 1.0f, pan = 0.0f, delayMs = 0.0f;
};

/**
 * Generator + modulated reverb stages, run on the audio thread.
 * prepare() allocates; everything else is allocation-free and lock-free.
 *
 * Per block: setSettings(), then for each chunk processInput() (advances the waves, delays the
 * reverb input) and processWet() (level, colour, width, position of the reverb). When the generator
 * is off and every stage has settled back to neutral, the signal is untouched (bit-exact); the calls
 * only keep the delay history and the colour filter following the signal, so that switching on again
 * starts without a jump.
 */
class WaveModulator {
public:
    static constexpr int kControlInterval = 32;   ///< samples per generator step (1.5 kHz at 48 kHz)
    static constexpr float kMaxDelayMs = 50.0f;

    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setSettings(const WaveSettings& s, const ModulationDepths& d);

    /** Advance by n samples (n <= maxBlock) and apply the modulated delay to the reverb input in place. */
    void processInput(float* mono, int n);
    /** Apply level, colour, width and position modulation to the reverb (after the convolution). */
    void processWet(float* left, float* right, int n);

    /** Optional: every generator step pushes its value here (the editor's scope). Set before processing. */
    void setHistory(FloatHistory* h) { history = h; }

    /** True while anything is modulated (or still returning to neutral). */
    bool isActive() const { return active; }
    const WaveState& generatorState() const { return generator.state(); }
    ModulationReadout readout() const;

private:
    struct Stage {   // control-rate value, linearly interpolated per sample
        float current = 0.0f, increment = 0.0f, smoothed = 0.0f;
    };
    void controlStep();
    bool settledNeutral() const;

    double fs = 48000.0;
    int maxBlock = 0;
    WaveSettings settings{};
    ModulationDepths depthsTarget{}, depths{};
    WaveGenerator generator;
    bool active = false;
    int toNextControl = 0;
    float mCurrent = 0.0f, mIncrement = 0.0f;
    Stage wetGain{1.0f, 0.0f, 1.0f}, shelfGain{1.0f, 0.0f, 1.0f}, width{1.0f, 0.0f, 1.0f}, panL{1.0f, 0.0f, 1.0f}, panR{1.0f, 0.0f, 1.0f};
    float stageCoeff = 1.0f, delayFollowInv = 1.0f;
    float delayTarget = 0.0f, delayNow = 0.0f;  // samples
    bool chunkNeedsWet = false;
    FloatHistory* history = nullptr;   // processInput ran for this chunk: processWet must apply it
    float shelfG1 = 0.0f, shelfStateL = 0.0f, shelfStateR = 0.0f;
    std::vector<float> delayLine;
    std::size_t delayMask = 0, delayWrite = 0;
    // Per-sample stage values of the current chunk (filled by processInput, used by processWet).
    std::vector<float> wetBuf, shelfBuf, widthBuf, panLBuf, panRBuf;
    float mTargetLast = 0.0f;
    /** Slow peak follower of |m| (instant attack, ~10 s release): sets the level compensation below. */
    float mPeak = 0.0f;
};

/**
 * Single-producer single-consumer "latest value" exchange (triple buffer): the audio thread
 * publishes without ever waiting, the editor reads the newest complete copy.
 */
template <typename T>
class LatestValue {
public:
    void publish(const T& v) {   // producer only
        buffers[static_cast<std::size_t>(back)] = v;
        const int prev = middle.exchange(back | kFresh, std::memory_order_acq_rel);
        back = prev & kIndex;
    }
    bool read(T& out) {          // consumer only; false if nothing new since the last read
        if ((middle.load(std::memory_order_relaxed) & kFresh) == 0) return false;
        const int prev = middle.exchange(front, std::memory_order_acq_rel);
        front = prev & kIndex;
        out = buffers[static_cast<std::size_t>(front)];
        return true;
    }

private:
    static constexpr int kFresh = 4, kIndex = 3;
    T buffers[3]{};
    std::atomic<int> middle{1};
    int back = 0, front = 2;
};

/** SPSC ring of floats (modulation history for the editor's scope). Writer never waits; old values are overwritten. */
class FloatHistory {
public:
    static constexpr std::size_t kSize = 8192;
    void push(float v) {
        const auto w = written.load(std::memory_order_relaxed);
        data[w & (kSize - 1)].store(v, std::memory_order_relaxed);
        written.store(w + 1, std::memory_order_release);
    }
    /** Copies values pushed since `from` (at most kSize) into dst; returns the new position. */
    std::uint64_t readSince(std::uint64_t from, std::vector<float>& dst) const {
        const auto w = written.load(std::memory_order_acquire);
        if (w - from > kSize) from = w - kSize;
        for (auto i = from; i < w; ++i) dst.push_back(data[i & (kSize - 1)].load(std::memory_order_relaxed));
        return w;
    }

private:
    std::atomic<float> data[kSize]{};
    std::atomic<std::uint64_t> written{0};
};

} // namespace space::modulation
