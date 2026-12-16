#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <vector>

namespace spacereverb::eq {

/**
 * One analyser tap: the audio thread pushes samples (mono sum of the channels), the message
 * thread pulls them. Single producer, single consumer, lock-free (juce::AbstractFifo); the buffer
 * is allocated once in the constructor. When the reader falls behind, new samples are dropped
 * (the picture freezes for a moment, the audio never waits). Nothing is written while the
 * analyser is closed, so it costs nothing then.
 */
class SpectrumTap {
public:
    static constexpr int kCapacity = 1 << 15;
    SpectrumTap() : fifo(kCapacity), data(static_cast<std::size_t>(kCapacity), 0.0f) {}

    /** Audio thread. b may be null (mono). */
    void push(const float* a, const float* b, int n) noexcept {
        int s1, n1, s2, n2;
        fifo.prepareToWrite(n, s1, n1, s2, n2);
        write(a, b, 0, s1, n1);
        write(a, b, n1, s2, n2);
        fifo.finishedWrite(n1 + n2);
    }

    /** Message thread: copies up to max samples into dst, returns how many. */
    int pull(float* dst, int max) noexcept {
        int s1, n1, s2, n2;
        fifo.prepareToRead(max, s1, n1, s2, n2);
        std::copy(data.begin() + s1, data.begin() + s1 + n1, dst);
        std::copy(data.begin() + s2, data.begin() + s2 + n2, dst + n1);
        fifo.finishedRead(n1 + n2);
        return n1 + n2;
    }

private:
    void write(const float* a, const float* b, int from, int start, int n) noexcept {
        for (int i = 0; i < n; ++i)
            data[static_cast<std::size_t>(start + i)] = b != nullptr ? 0.5f * (a[from + i] + b[from + i]) : a[from + i];
    }
    juce::AbstractFifo fifo;
    std::vector<float> data;
};

/** The four analyser taps of the plugin. */
struct SpectrumTaps {
    enum Tap { InputBefore = 0, InputAfter, ReverbBefore, ReverbAfter, Count };
    SpectrumTap taps[Count];
    /** Set by the editor while an analyser is on screen; the audio thread only feeds the taps then. */
    std::atomic<bool> active{false};
};

} // namespace spacereverb::eq
