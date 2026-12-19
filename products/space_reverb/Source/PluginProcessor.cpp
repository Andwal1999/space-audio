#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SceneParameters.h"
#include "space/acoustics/Simulator.h"
#include <cmath>

namespace spacereverb {

SpaceReverbProcessor::SpaceReverbProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, &undoManager, "SPACE_REVERB", createParameterLayout()),
      worker(*this) {
    for (const auto& id : sceneParameterIds()) state.addParameterListener(id, this);
    // A preset change is one undo step, separate from the edits before it.
    presets.onBeforeApply = [this] { undoManager.beginNewTransaction(); worker.markPresetChange(); };
    inputEqRefs.bind(state, eq::Target::Input);
    reverbEqRefs.bind(state, eq::Target::Reverb);
    worker.startThread(juce::Thread::Priority::normal); // low priority starved the simulation under DAW load
}

SpaceReverbProcessor::~SpaceReverbProcessor() {
    for (const auto& id : sceneParameterIds()) state.removeParameterListener(id, this);
    worker.stopThread(4000);
    delete pending.exchange(nullptr);
    freeRetiredSets();
    delete current;
    delete previous;
    delete incoming;
    delete ringing;
}

bool SpaceReverbProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void SpaceReverbProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    maxBlock = juce::jmax(1, samplesPerBlock);
    for (auto* v : {&mono, &wetL, &wetR, &prevL, &prevR, &inNew, &inOld, &ringL, &ringR, &zeros}) v->assign(static_cast<std::size_t>(maxBlock), 0.0f);
    spillLen = juce::jmax(1, static_cast<int>(0.08 * sampleRate)); // 80 ms input crossfade on a preset change
    spillEnd = 0;
    delete ringing; ringing = nullptr; ringRemaining = 0; ringingActive = false;
    catchIn.assign(static_cast<std::size_t>(juce::jmax(256, maxBlock)), 0.0f);
    catchOut.assign(catchIn.size(), 0.0f);
    dryGain.reset(sampleRate, 0.05);
    wetGain.reset(sampleRate, 0.05);
    fadeLen = juce::jmax(1, static_cast<int>(0.08 * sampleRate)); // 80 ms crossfade between IRs
    waveParams.read(waveSettings, waveDepths);
    waves.setSettings(waveSettings, waveDepths);
    waves.prepare(sampleRate, maxBlock);
    waves.setHistory(&waveHistory);
    inputEqRefs.apply(inputEq);
    reverbEqRefs.apply(reverbEq);
    inputEq.prepare(sampleRate);   // settings jump to the current parameter values, state cleared
    reverbEq.prepare(sampleRate);
    setLatencySamples(0);
    {
        // History for priming new IRs: the longest IR plus the convolver pipeline, plus margin
        // for the time the worker needs to read it.
        const std::lock_guard<std::mutex> lock(ringLock);
        const auto needed = static_cast<std::size_t>((space::kMaxIrLengthS + 3.0) * sampleRate) + 4 * space::render::Convolver::kDefaultMaxBlock;
        std::size_t size = 1;
        while (size < needed) size <<= 1;
        if (ring.size() != size) ring.assign(size, 0.0f);
        else std::fill(ring.begin(), ring.end(), 0.0f);
        ringMask = size - 1;
    }
    if (sampleRate != currentRate.load()) {
        // IRs depend on the sample rate: drop them (not on the audio thread) and simulate again.
        delete current; current = nullptr;
        delete previous; previous = nullptr;
        delete incoming; incoming = nullptr;
        delete pending.exchange(nullptr);
        currentRate = sampleRate;
        worker.markDirty();
    } else {
        if (current) for (auto& c : current->channels) c->reset();
        if (current) current->fedUpTo = written.load();
        if (incoming) { delete previous; previous = current; current = incoming; incoming = nullptr; fadePos = 0; }
    }
    readyForNext = previous == nullptr && incoming == nullptr;
}

void SpaceReverbProcessor::parameterChanged(const juce::String& id, float) {
    // In PHYSICAL mode the creative values are not used: changing them must not restart the simulation.
    if (creativeParameterIds().contains(id) && !isCreativeMode(state)) return;
    worker.markDirty();
}

void SpaceReverbProcessor::submitConvolvers(std::unique_ptr<space::render::ConvolverSet> set) {
    freeRetiredSets();
    delete pending.exchange(set.release()); // a set not yet taken by the audio thread is replaced
}

void SpaceReverbProcessor::readHistory(std::int64_t from, std::int64_t to, float* dst) const {
    // The input before the last spill-over belongs to the old space (still ringing out on its own): a new
    // set is primed only with what the current space has heard, faded in exactly as the live input was.
    const auto at = spillAt.load(std::memory_order_acquire);
    for (std::int64_t i = from; i < to; ++i) {
        const float x = i < 0 ? 0.0f : ring[static_cast<std::size_t>(i) & ringMask];
        *dst++ = x * spillGain(i, at);
    }
}

void SpaceReverbProcessor::submitSpillover(std::unique_ptr<space::render::ConvolverSet> set) {
    set->spillover = true;
    set->fedUpTo = -1;
    // Until the audio thread has taken it, a set primed meanwhile must not hear the old input either.
    spillAt.store(kSpillPending, std::memory_order_release);
    submitConvolvers(std::move(set));
}

void SpaceReverbProcessor::feedFromHistory(space::render::ConvolverSet& set, std::int64_t to, float* scratchIn, float* scratchOut,
                                           std::size_t chunk) const {
    while (set.fedUpTo < to) {
        const auto n = static_cast<int>(std::min<std::int64_t>(static_cast<std::int64_t>(chunk), to - set.fedUpTo));
        readHistory(set.fedUpTo, set.fedUpTo + n, scratchIn);
        for (auto& c : set.channels) c->process(scratchIn, scratchOut, n);
        set.fedUpTo += n;
    }
}

bool SpaceReverbProcessor::primeAndSubmit(std::unique_ptr<space::render::ConvolverSet> set, const std::function<bool()>& shouldStop) {
    if (set->silent || set->channels.empty()) { submitConvolvers(std::move(set)); return true; }
    {
        const std::lock_guard<std::mutex> lock(ringLock);
        if (ring.empty()) { submitConvolvers(std::move(set)); return true; }
        // 1. The history that determines the state: IR length + pipeline (cheap: older samples only
        //    fill the frequency-domain delay lines).
        std::size_t len = 0;
        for (const auto& c : set->channels) len = std::max(len, c->primeLength());
        len = std::min(len, ring.size() / 2);
        const std::int64_t end = written.load(std::memory_order_acquire);
        std::vector<float> hist(len);
        readHistory(end - static_cast<std::int64_t>(len), end, hist.data());
        for (auto& c : set->channels) c->prime(hist.data(), hist.size());
        set->fedUpTo = end;

        // 2. Wait until the audio thread can start a crossfade right away (no fade or catch-up
        //    running), keeping up with the input meanwhile; then hand over with a small gap that the
        //    audio thread closes itself. If the host stops calling processBlock, hand over anyway.
        std::vector<float> in(4096), out(4096);
        auto lastWritten = written.load(std::memory_order_acquire);
        auto lastMove = juce::Time::getMillisecondCounterHiRes();
        for (;;) {
            feedFromHistory(*set, written.load(std::memory_order_acquire), in.data(), out.data(), in.size());
            if (readyForNext.load() && pending.load() == nullptr) {
                feedFromHistory(*set, written.load(std::memory_order_acquire), in.data(), out.data(), in.size());
                break;
            }
            const auto w = written.load(std::memory_order_acquire);
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (w != lastWritten) { lastWritten = w; lastMove = now; }
            if (shouldStop()) return false; // stale (newer settings arrived) or shutting down: dropped
            if (now - lastMove > 100.0) break;
            juce::Thread::sleep(1);
        }
    }
    submitConvolvers(std::move(set));
    return true;
}

void SpaceReverbProcessor::publishVisualSnapshot(VisualSnapshotPtr s) {
    const std::lock_guard<std::mutex> lock(snapshotLock);
    snapshot = std::move(s);
}

VisualSnapshotPtr SpaceReverbProcessor::getVisualSnapshot() const {
    const std::lock_guard<std::mutex> lock(snapshotLock);
    return snapshot;
}

void SpaceReverbProcessor::freeRetiredSets() {
    for (auto& slot : retired) delete slot.exchange(nullptr);
}

void SpaceReverbProcessor::renderWet(space::render::ConvolverSet* set, const float* in, float* l, float* r, int n) {
    if (set == nullptr || set->silent || set->channels.empty()) {
        std::fill(l, l + n, 0.0f);
        std::fill(r, r + n, 0.0f);
        return;
    }
    set->channels[0]->process(in, l, n);
    if (set->channels.size() > 1) set->channels[1]->process(in, r, n);
    else std::copy(l, l + n, r);
}

void SpaceReverbProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int total = buffer.getNumSamples();

    // Retire the faded-out set (the worker deletes it).
    if (previous != nullptr && fadePos >= fadeLen) {
        for (auto& slot : retired) {
            space::render::ConvolverSet* expected = nullptr;
            if (slot.compare_exchange_strong(expected, previous)) { previous = nullptr; break; }
        }
    }
    // A new set first catches up with the input (it was primed with the history up to a moment
    // shortly before), then crossfades in. Only one set is caught up / faded at a time.
    if (previous == nullptr && incoming == nullptr)
        if (auto* next = pending.exchange(nullptr)) {
            if (next->spillover) {
                // A new space: the current one rings out (its input fades to zero), the new one starts now
                // (its input fades in). A set still ringing from an earlier switch fades out quickly.
                if (ringing != nullptr) { previous = ringing; fadePos = 0; previousMuted = true; }
                ringing = current;
                ringRemaining = spillLen;
                if (ringing != nullptr)
                    for (const auto& c : ringing->channels) ringRemaining = std::max<std::int64_t>(ringRemaining, static_cast<std::int64_t>(c->primeLength()) + spillLen);
                // The old space keeps hearing the input until the new one's first sound (its direct sound, later
                // in a larger room) has arrived: otherwise the reverb would drop out for that time of flight.
                const auto now = written.load(std::memory_order_relaxed);
                const auto delay = ringing != nullptr ? std::max<std::int64_t>(0, next->onsetSamples - ringing->onsetSamples) : 0;
                spillOldAt = now + std::min<std::int64_t>(delay, static_cast<std::int64_t>(getSampleRate()));
                spillEnd = spillOldAt + spillLen;
                ringRemaining += spillOldAt - now;
                current = next;
                spillAt.store(now, std::memory_order_release);
                ++setsTakenOver;
            } else if (next->silent || next->channels.empty() || next->fedUpTo < 0) { previous = current; current = next; fadePos = 0; previousMuted = false; ++setsTakenOver; }
            else incoming = next;
        }
    // Input equalizer: in place on the input channels, so the dry path and the reverb feed both hear it.
    const bool analyse = spectrum.active.load(std::memory_order_relaxed);
    if (analyse && numIn > 0)
        spectrum.taps[eq::SpectrumTaps::InputBefore].push(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, total);
    inputEqRefs.apply(inputEq);
    reverbEqRefs.apply(reverbEq);
    inputEq.process(buffer.getArrayOfWritePointers(), juce::jmin(numIn, 2), total);
    if (analyse && numIn > 0)
        spectrum.taps[eq::SpectrumTaps::InputAfter].push(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, total);

    dryGain.setTargetValue(juce::Decibels::decibelsToGain(state.getRawParameterValue(pid::dry)->load(), -59.9f));
    wetGain.setTargetValue(juce::Decibels::decibelsToGain(state.getRawParameterValue(pid::wet)->load(), -59.9f));
    waveParams.read(waveSettings, waveDepths);
    waves.setSettings(waveSettings, waveDepths);

    for (int start = 0; start < total; start += maxBlock) {
        const int n = juce::jmin(maxBlock, total - start);
        for (int i = 0; i < n; ++i) {
            float s = 0.0f;
            for (int c = 0; c < numIn; ++c) s += buffer.getSample(c, start + i);
            mono[i] = numIn > 0 ? s / static_cast<float>(numIn) : 0.0f;
        }
        // Wave generator: advances the waves and applies the modulated delay to the reverb input
        // (before the history ring, so new impulse responses are primed with what the reverb heard).
        waves.processInput(mono.data(), n);
        const std::int64_t at = written.load(std::memory_order_relaxed);
        if (incoming != nullptr) {
            // Catch up by at most two chunks per chunk in real time (a short, bounded extra cost),
            // or all at once when rendering offline.
            const auto lag = at - incoming->fedUpTo;
            const auto budget = isNonRealtime() ? lag : static_cast<std::int64_t>(2 * n);
            if (lag > static_cast<std::int64_t>(ring.size()) - 2 * maxBlock) incoming->fedUpTo = at; // history lost: accept
            else feedFromHistory(*incoming, incoming->fedUpTo + std::min(lag, budget), catchIn.data(), catchOut.data(), catchIn.size());
            if (incoming->fedUpTo == at) { previous = current; current = incoming; incoming = nullptr; fadePos = 0; previousMuted = false; ++setsTakenOver; }
        }
        if (!ring.empty()) {
            for (int i = 0; i < n; ++i) ring[static_cast<std::size_t>(at + i) & ringMask] = mono[static_cast<std::size_t>(i)];
            written.store(at + n, std::memory_order_release);
        }
        if (current != nullptr) current->fedUpTo = at + n;
        const float* newIn = mono.data();
        if (at < spillEnd) {
            // Input crossfade of a spill-over: the new space hears the input fade in, the old one fade out
            // (delayed by the difference of their first arrivals).
            const auto newAt = spillAt.load(std::memory_order_relaxed);
            for (int i = 0; i < n; ++i) {
                const float x = mono[static_cast<std::size_t>(i)];
                inNew[static_cast<std::size_t>(i)] = spillGain(at + i, newAt) * x;
                inOld[static_cast<std::size_t>(i)] = (1.0f - spillGain(at + i, spillOldAt)) * x;
            }
            newIn = inNew.data();
        } else if (ringing != nullptr) {
            std::fill(inOld.begin(), inOld.begin() + n, 0.0f);
        }
        renderWet(current, newIn, wetL.data(), wetR.data(), n);
        const bool fading = previous != nullptr && fadePos < fadeLen;
        // A set replaced while it was ringing out after a spill-over gets no more input (its input already faded out).
        if (fading) renderWet(previous, previousMuted ? zeros.data() : mono.data(), prevL.data(), prevR.data(), n);

        if (fading) {
            for (int i = 0; i < n; ++i) {
                const float t = fadePos < fadeLen ? static_cast<float>(fadePos) / static_cast<float>(fadeLen) : 1.0f;
                const float gNew = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::pi * t);
                if (previousMuted) {
                    // An earlier tail cut short by a second preset change: it fades out on its own, on top of
                    // the current space and the tail ringing out now (never a crossfade against them).
                    wetL[i] += (1.0f - gNew) * prevL[i];
                    wetR[i] += (1.0f - gNew) * prevR[i];
                } else {
                    wetL[i] = gNew * wetL[i] + (1.0f - gNew) * prevL[i];
                    wetR[i] = gNew * wetR[i] + (1.0f - gNew) * prevR[i];
                }
                ++fadePos;
            }
        }
        if (ringing != nullptr) {
            // The old space rings out with nothing more fed in, to the end of its impulse response. Added after the
            // crossfade above: a quality upgrade of the new space (draft -> full) must not fade the old tail.
            renderWet(ringing, inOld.data(), ringL.data(), ringR.data(), n);
            for (int i = 0; i < n; ++i) { wetL[i] += ringL[i]; wetR[i] += ringR[i]; }
            ringRemaining -= n;
            if (ringRemaining <= 0) {
                for (auto& slot : retired) {
                    space::render::ConvolverSet* expected = nullptr;
                    if (slot.compare_exchange_strong(expected, ringing)) { ringing = nullptr; break; }
                }
            }
        }
        // Reverb equalizer: on the wet signal only, before the wet level.
        if (analyse) spectrum.taps[eq::SpectrumTaps::ReverbBefore].push(wetL.data(), wetR.data(), n);
        float* wet[2] = {wetL.data(), wetR.data()};
        reverbEq.process(wet, 2, n);
        if (analyse) spectrum.taps[eq::SpectrumTaps::ReverbAfter].push(wetL.data(), wetR.data(), n);
        // Wave generator, after the reverb EQ: level, colour, width and position of the reverb
        // (a performance effect on top of the corrected reverb; no-op when it is off).
        waves.processWet(wetL.data(), wetR.data(), n);

        for (int i = 0; i < n; ++i) {
            const float l = wetL[i], r = wetR[i];
            const float dg = dryGain.getNextValue(), wg = wetGain.getNextValue();
            const float inL = numIn > 0 ? buffer.getSample(0, start + i) : 0.0f;
            const float inR = numIn > 1 ? buffer.getSample(1, start + i) : inL;
            if (numOut == 1) {
                buffer.setSample(0, start + i, dg * inL + wg * 0.5f * (l + r));
            } else {
                buffer.setSample(0, start + i, dg * inL + wg * l);
                buffer.setSample(1, start + i, dg * inR + wg * r);
            }
        }
    }
    for (int c = 2; c < numOut; ++c) buffer.clear(c, 0, total);
    readyForNext.store(previous == nullptr && incoming == nullptr);
    ringingActive.store(ringing != nullptr, std::memory_order_relaxed);
    waveStateOut.publish(waves.generatorState());
    waveReadoutOut.publish(waves.readout());
}

void SpaceReverbProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void SpaceReverbProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(state.state.getType())) {
            worker.markPresetChange();
            state.replaceState(juce::ValueTree::fromXml(*xml));
            undoManager.clearUndoHistory(); // the old steps belong to a state that is gone
        }
    worker.markDirty();
}

void SpaceReverbProcessor::selectComparisonSlot(int slot) {
    slot = juce::jlimit(0, 1, slot);
    if (slot == comparisonSlot) return;
    comparison[static_cast<std::size_t>(comparisonSlot)] = state.copyState();
    auto& target = comparison[static_cast<std::size_t>(slot)];
    comparisonSlot = slot;
    if (!target.isValid()) return; // first use: the new slot starts with the current settings
    worker.markPresetChange();
    state.replaceState(target.createCopy());
    undoManager.clearUndoHistory();
    worker.markDirty();
}

juce::AudioProcessorEditor* SpaceReverbProcessor::createEditor() { return new SpaceReverbEditor(*this); }

} // namespace spacereverb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new spacereverb::SpaceReverbProcessor(); }
