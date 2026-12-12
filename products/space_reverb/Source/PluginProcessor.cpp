#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SceneParameters.h"
#include <cmath>

namespace spacereverb {

SpaceReverbProcessor::SpaceReverbProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "SPACE_REVERB", createParameterLayout()),
      worker(*this) {
    for (const auto& id : sceneParameterIds()) state.addParameterListener(id, this);
    worker.startThread(juce::Thread::Priority::normal); // low priority starved the simulation under DAW load
}

SpaceReverbProcessor::~SpaceReverbProcessor() {
    for (const auto& id : sceneParameterIds()) state.removeParameterListener(id, this);
    worker.stopThread(4000);
    delete pending.exchange(nullptr);
    freeRetiredSets();
    delete current;
    delete previous;
}

bool SpaceReverbProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void SpaceReverbProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    maxBlock = juce::jmax(1, samplesPerBlock);
    for (auto* v : {&mono, &wetL, &wetR, &prevL, &prevR}) v->assign(static_cast<std::size_t>(maxBlock), 0.0f);
    dryGain.reset(sampleRate, 0.05);
    wetGain.reset(sampleRate, 0.05);
    fadeLen = juce::jmax(1, static_cast<int>(0.08 * sampleRate)); // 80 ms crossfade between IRs
    setLatencySamples(0);
    if (sampleRate != currentRate.load()) {
        // IRs depend on the sample rate: drop them (not on the audio thread) and simulate again.
        delete current; current = nullptr;
        delete previous; previous = nullptr;
        delete pending.exchange(nullptr);
        currentRate = sampleRate;
        worker.markDirty();
    } else {
        if (current) for (auto& c : current->channels) c->reset();
    }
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

    // Take a new IR set when no crossfade is running and the last faded-out set has been retired.
    if (previous == nullptr) {
        if (auto* next = pending.exchange(nullptr)) {
            previous = current;
            current = next;
            fadePos = 0;
        }
    } else if (fadePos >= fadeLen) {
        for (auto& slot : retired) {
            space::render::ConvolverSet* expected = nullptr;
            if (slot.compare_exchange_strong(expected, previous)) { previous = nullptr; break; }
        }
        // Take a waiting set in the same block, so a finished fade never delays the next IR.
        if (previous == nullptr)
            if (auto* next = pending.exchange(nullptr)) { previous = current; current = next; fadePos = 0; }
    }

    dryGain.setTargetValue(juce::Decibels::decibelsToGain(state.getRawParameterValue(pid::dry)->load(), -59.9f));
    wetGain.setTargetValue(juce::Decibels::decibelsToGain(state.getRawParameterValue(pid::wet)->load(), -59.9f));

    for (int start = 0; start < total; start += maxBlock) {
        const int n = juce::jmin(maxBlock, total - start);
        for (int i = 0; i < n; ++i) {
            float s = 0.0f;
            for (int c = 0; c < numIn; ++c) s += buffer.getSample(c, start + i);
            mono[i] = numIn > 0 ? s / static_cast<float>(numIn) : 0.0f;
        }
        renderWet(current, mono.data(), wetL.data(), wetR.data(), n);
        const bool fading = previous != nullptr && fadePos < fadeLen;
        if (fading) renderWet(previous, mono.data(), prevL.data(), prevR.data(), n);

        for (int i = 0; i < n; ++i) {
            float l = wetL[i], r = wetR[i];
            if (fading) {
                const float t = fadePos < fadeLen ? static_cast<float>(fadePos) / static_cast<float>(fadeLen) : 1.0f;
                const float gNew = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::pi * t);
                l = gNew * l + (1.0f - gNew) * prevL[i];
                r = gNew * r + (1.0f - gNew) * prevR[i];
                ++fadePos;
            }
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
}

void SpaceReverbProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void SpaceReverbProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(state.state.getType())) state.replaceState(juce::ValueTree::fromXml(*xml));
    worker.markDirty();
}

juce::AudioProcessorEditor* SpaceReverbProcessor::createEditor() { return new SpaceReverbEditor(*this); }

} // namespace spacereverb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new spacereverb::SpaceReverbProcessor(); }
