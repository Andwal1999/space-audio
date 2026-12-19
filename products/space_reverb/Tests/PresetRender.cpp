// Checks the built-in preset library through the real plugin parameters and, optionally, renders
// every preset for listening.
//   SpaceReverbPresetRender --check                 every preset loads and simulates (draft), round trip
//   SpaceReverbPresetRender --out DIR [--input dry.wav]   full quality: DIR/<nn_name>/ir.wav (+ wet.wav), summary.md
//   --profile        print the time of each simulation stage
//   --filter TEXT    only presets whose category or name contains TEXT (e.g. --filter "Wokal")
//   --json FILE      presets from a library file instead of the built-in ones (for designing presets)
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/Simulator.h"
#include "space/core/FFT.h"
#include "space/core/Wav.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

using namespace spacereverb;

static int failures = 0;
static void check(bool ok, const juce::String& what) {
    std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what.toRawUTF8());
    if (!ok) ++failures;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add(juce::String::fromUTF8(argv[i]));
    const bool full = args.contains("--out");
    const juce::File outDir = full ? juce::File::getCurrentWorkingDirectory().getChildFile(args[args.indexOf("--out") + 1]) : juce::File();
    std::vector<std::vector<double>> dry;
    int dryRate = 0;
    if (args.contains("--input")) space::readWav(args[args.indexOf("--input") + 1].toStdString(), dry, dryRate);

    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    auto& pm = p->getPresets();
    check(pm.builtins().size() >= 20, "built-in library has " + juce::String(static_cast<int>(pm.builtins().size())) + " presets");
    const juce::String filter = args.contains("--filter") ? args[args.indexOf("--filter") + 1] : juce::String();
    std::vector<Preset> library;
    if (args.contains("--json")) {
        const auto parsed = juce::JSON::parse(juce::File::getCurrentWorkingDirectory().getChildFile(args[args.indexOf("--json") + 1]));
        if (auto* arr = parsed.getProperty("presets", {}).getArray())
            for (const auto& v : *arr) { Preset q; if (PresetManager::fromJson(v, q)) library.push_back(q); }
        check(!library.empty(), "library file has presets");
    } else {
        library = pm.builtins();
    }

    juce::String summary;
    summary << "# Presety SPACE REVERB (render kontrolny)\n\n| Preset | Tryb | V [m³] | c [m/s] | T30 125 Hz [s] | T30 1 kHz [s] | T30 4 kHz [s] | IR [s] |\n|---|---|---|---|---|---|---|---|\n";
    int index = 0;
    for (const auto& preset : library) {
        ++index;
        if (filter.isNotEmpty() && !preset.category.contains(filter) && !preset.name.contains(filter)) continue;
        pm.apply(preset);
        // Every key of the preset must be understood (no typo'd material or gas silently ignored).
        for (const auto& nv : preset.values)
            check(p->state.getParameter(nv.name.toString()) != nullptr, preset.name + ": parameter " + nv.name.toString());
        for (const auto& nv : preset.values)
            if (nv.value.isString())
                check(pm.isKnownValue(nv.name.toString(), nv.value), preset.name + ": value '" + nv.value.toString() + "' of " + nv.name.toString());
        if (!args.contains("--json")) check(!pm.isModified() && pm.currentName() == preset.name, preset.name + ": applied, not modified");

        const auto scene = buildScene(p->state, 48000.0, !full);
        try {
            const auto r = space::simulate(scene);
            const bool creativePreset = preset.values["mode"].toString() == "creative";
            check(r.creativeActive == creativePreset, preset.name + (creativePreset ? ": creative result" : ": physical result"));
            const bool vacuum = preset.values["medium"].toString() == "vacuum";
            check(r.silent == vacuum, preset.name + (vacuum ? ": vacuum is silent" : ": produces a response"));
            double t30 = 0.0, t125 = 0.0, t4k = 0.0;
            if (!r.silent) {
                const auto d = space::analyseDecay(r.receivers[0].ir, 48000.0);
                t125 = d[1].t30S; t30 = d[4].t30S; t4k = d[6].t30S;
            }
            std::printf("    %-34s V=%9.1f m3  c=%7.1f m/s  T30 125/1k/4k = %5.2f / %5.2f / %5.2f s  IR=%5.2f s  %.0f ms\n", preset.name.toRawUTF8(),
                        r.volume, r.medium.speedOfSound.value, t125, t30, t4k, r.lengthS, r.elapsedS * 1000.0);
            if (args.contains("--profile"))
                std::printf("      etapy [ms]: promienie %.0f | odbicia wczesne %.0f | ogon %.0f | mody %.0f | składanie %.0f\n",
                            r.stageTimes.trace * 1e3, r.stageTimes.early * 1e3, r.stageTimes.late * 1e3, r.stageTimes.modal * 1e3,
                            r.stageTimes.finish * 1e3);
            summary << "| " << preset.name << " | " << (creativePreset ? "kreatywny" : "fizyczny") << " | "
                    << juce::String(juce::roundToInt(r.volume)) << " | " << (r.silent ? juce::String("-") : juce::String(juce::roundToInt(r.medium.speedOfSound.value)))
                    << " | " << (r.silent ? juce::String("-") : juce::String(t125, 2)) << " | " << (r.silent ? juce::String("-") : juce::String(t30, 2))
                    << " | " << (r.silent ? juce::String("-") : juce::String(t4k, 2)) << " | " << juce::String(r.lengthS, 2) << " |\n";
            if (full && !r.silent) {
                const auto dir = outDir.getChildFile(juce::String(index).paddedLeft('0', 2) + "_" + juce::File::createLegalFileName(preset.name).replaceCharacter(' ', '_'));
                dir.createDirectory();
                std::vector<std::vector<double>> ir;
                for (const auto& rr : r.receivers) ir.push_back(rr.ir);
                space::writeWavFloat32(dir.getChildFile("ir.wav").getFullPathName().toStdString(), ir, 48000);
                if (!dry.empty() && dryRate == 48000) {
                    std::vector<double> mono(dry[0].size(), 0.0);
                    for (const auto& ch : dry) for (std::size_t i = 0; i < mono.size(); ++i) mono[i] += ch[i] / static_cast<double>(dry.size());
                    std::vector<std::vector<double>> wet;
                    double peak = 0.0;
                    for (const auto& rr : r.receivers) {
                        wet.push_back(space::convolve(mono, rr.ir));
                        for (double v : wet.back()) peak = std::max(peak, std::abs(v));
                    }
                    if (peak > 0.0) for (auto& ch : wet) for (auto& v : ch) v *= 0.5 / peak; // -6 dBFS peak
                    space::writeWavFloat32(dir.getChildFile("wet.wav").getFullPathName().toStdString(), wet, 48000);
                }
            }
        } catch (const std::exception& e) {
            check(false, preset.name + ": simulation error " + e.what());
        }
    }

    // Round trip: capture -> JSON -> parse -> apply on a fresh instance gives the same parameters.
    {
        pm.apply(pm.builtins()[3]);
        p->state.getParameter(pid::temperature)->setValueNotifyingHost(p->state.getParameter(pid::temperature)->convertTo0to1(31.5f));
        check(pm.isModified(), "changing a parameter marks the preset as modified");
        const auto json = PresetManager::toJson(pm.capture("Test"));
        Preset back;
        check(PresetManager::fromJson(juce::JSON::parse(json), back), "preset JSON parses");
        std::unique_ptr<SpaceReverbProcessor> q(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
        q->getPresets().apply(back);
        bool same = true;
        for (auto* prm : p->getParameters()) {
            auto* rp = dynamic_cast<juce::RangedAudioParameter*>(prm);
            if (rp == nullptr || !PresetManager::isPresetParameter(rp->getParameterID())) continue;
            same = same && std::abs(rp->getValue() - q->state.getParameter(rp->getParameterID())->getValue()) < 1e-5f;
        }
        check(same, "capture / JSON / apply round trip keeps every space parameter");
        check(juce::approximatelyEqual(q->state.getParameter(pid::dry)->getValue(), q->state.getParameter(pid::dry)->getDefaultValue()),
              "presets do not touch Dry");
    }

    if (full) outDir.getChildFile("summary.md").replaceWithText(summary);
    std::printf("%s (%d failure(s))\n", failures == 0 ? "ALL PRESET CHECKS PASSED" : "PRESET CHECKS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
