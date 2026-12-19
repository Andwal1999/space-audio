// Renders the SPACE REVERB editor to PNG files (BASIC, ADVANCED, vacuum) for visual review.
// Usage: SpaceReverbEditorSnapshot <output-dir> [--eq-only]
#include "../Source/PluginEditor.h"
#include "../Source/ui/SignalChain.h"
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "../Source/eq/EqParameters.h"
#include "space/materials/MaterialLibrary.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

using namespace spacereverb;

static void setParam(SpaceReverbProcessor& p, const char* id, float plain) {
    auto* prm = p.state.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

static void pump(SpaceReverbProcessor& p, int maxMs) {
    const auto t0 = juce::Time::getMillisecondCounter();
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
    while (p.isSimulationBusy() && juce::Time::getMillisecondCounter() - t0 < static_cast<juce::uint32>(maxMs))
        juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
}

static bool save(juce::Component& c, const juce::File& f) {
    const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream out(f);
    juce::PNGImageFormat png;
    const bool ok = out.openedOk() && png.writeImageToStream(img, out);
    std::printf("%s %s\n", ok ? "wrote" : "FAILED", f.getFullPathName().toRawUTF8());
    return ok;
}

static bool clickButton(juce::Component& root, const juce::String& text) {
    for (auto* c : root.getChildren()) {
        if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) { b->triggerClick(); return true; }
        if (clickButton(*c, text)) return true;
    }
    return false;
}

static void collectButtons(juce::Component& root, const juce::String& text, std::vector<juce::TextButton*>& out) {
    for (auto* c : root.getChildren()) {
        if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) out.push_back(b);
        collectButtons(*c, text, out);
    }
}

// Prints the preset menu tree and checks the two main groups (Instrumenty, Pomieszczenia) with category submenus.
static void dumpMenu(const juce::PopupMenu& m, int depth, int& items) {
    for (juce::PopupMenu::MenuItemIterator it(m); it.next();) {
        const auto& item = it.getItem();
        if (item.subMenu != nullptr) {
            std::printf("%*s[%s]\n", depth * 2, "", item.text.toRawUTF8());
            dumpMenu(*item.subMenu, depth + 1, items);
        } else if (item.itemID != 0) {
            ++items;
        }
    }
}

static bool checkPresetMenu(juce::Component& root) {
    juce::ComboBox* box = nullptr;
    std::function<void(juce::Component&)> find = [&](juce::Component& c) {
        if (box == nullptr) if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getNumItems() > 50) box = b;
        for (auto* ch : c.getChildren()) find(*ch);
    };
    find(root);
    if (box == nullptr) { std::printf("FAILED: preset combo not found\n"); return false; }
    int items = 0;
    dumpMenu(*box->getRootMenu(), 0, items);
    juce::StringArray top;
    for (juce::PopupMenu::MenuItemIterator it(*box->getRootMenu()); it.next();)
        if (it.getItem().subMenu != nullptr) top.add(it.getItem().text);
    bool ok = top.size() >= 2 && top[0] == juce::String::fromUTF8("Instrumenty") && top[1] == "Pomieszczenia";
    // An item inside a nested submenu must still be selectable by id.
    box->setSelectedId(1, juce::dontSendNotification);
    ok = ok && box->getText().isNotEmpty() && items >= 80;
    std::printf("preset menu: %d presets, groups: %s -> %s\n", items, top.joinIntoString(", ").toRawUTF8(), ok ? "OK" : "FAILED");
    return ok;
}

// Equalizer view (KOREKCJA): both equalizers with typical settings and the analyser fed with pink noise.
static void setEqParam(SpaceReverbProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.state.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

static void feedAudio(SpaceReverbProcessor& p, double seconds) {
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    float b0 = 0, b1 = 0, b2 = 0;
    juce::Random rng(5);
    const int blocks = static_cast<int>(seconds * 48000.0 / 512);
    for (int k = 0; k < blocks; ++k) {
        for (int i = 0; i < 512; ++i) {  // pink noise (Kellet's economy filter), with a kick every 0.5 s
            const float w = rng.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99765f * b0 + w * 0.0990460f;
            b1 = 0.96300f * b1 + w * 0.2965164f;
            b2 = 0.57000f * b2 + w * 1.0526913f;
            const int t = (k * 512 + i) % 24000;
            const float kick = t < 4000 ? 0.6f * std::sin(6.2831853f * 55.0f * t / 48000.0f) * std::exp(-t / 1500.0f) : 0.0f;
            const float v = 0.08f * (b0 + b1 + b2 + w * 0.1848f) + kick;
            buf.setSample(0, i, v);
            buf.setSample(1, i, v);
        }
        p.processBlock(buf, midi);
        if (k % 2 == 1) juce::MessageManager::getInstance()->runDispatchLoopUntil(15);
    }
}

static bool eqShots(SpaceReverbProcessor& proc, juce::Component& ed, const juce::File& dir) {
    using space::render::EqFilterType;
    using eq::Target;
    struct B { Target t; int band; EqFilterType type; float f, g, q; int slope; };
    const B bands[] = {
        {Target::Input, 0, EqFilterType::HighPass, 60, 0, 0.707f, 1},  {Target::Input, 1, EqFilterType::LowShelf, 150, 3, 0.707f, 0},
        {Target::Input, 2, EqFilterType::Bell, 450, -4, 1.4f, 0},      {Target::Input, 3, EqFilterType::Bell, 3000, 5, 1.0f, 0},
        {Target::Input, 4, EqFilterType::HighShelf, 10000, 2, 0.707f, 0},
        {Target::Reverb, 0, EqFilterType::HighPass, 200, 0, 0.707f, 0}, {Target::Reverb, 2, EqFilterType::Bell, 2500, -6, 2.0f, 0},
        {Target::Reverb, 5, EqFilterType::LowPass, 7000, 0, 0.707f, 1},
    };
    for (const auto& b : bands) {
        setEqParam(proc, eq::id(b.t, b.band, "type"), static_cast<float>(b.type));
        setEqParam(proc, eq::id(b.t, b.band, "freq"), b.f);
        setEqParam(proc, eq::id(b.t, b.band, "gain"), b.g);
        setEqParam(proc, eq::id(b.t, b.band, "q"), b.q);
        setEqParam(proc, eq::id(b.t, b.band, "slope"), static_cast<float>(b.slope));
        setEqParam(proc, eq::id(b.t, b.band, "on"), 1.0f);
    }
    setEqParam(proc, eq::id(Target::Input, -1, "on"), 1.0f);
    setEqParam(proc, eq::id(Target::Input, -1, "gain"), -1.0f);
    setEqParam(proc, eq::id(Target::Reverb, -1, "on"), 1.0f);
    auto* editor = dynamic_cast<SpaceReverbEditor*>(&ed);
    bool ok = editor != nullptr;
    if (!ok) return false;
    editor->selectBlock(ui::SignalChain::InputEq);
    feedAudio(proc, 2.0);
    ok = save(ed, dir.getChildFile("editor_eq_input.png")) && ok;
    editor->selectBlock(ui::SignalChain::ReverbEq);
    feedAudio(proc, 3.0);
    ok = save(ed, dir.getChildFile("editor_eq_reverb.png")) && ok;
    editor->selectBlock(ui::SignalChain::Space);
    if (!ok) std::printf("FAILED: equalizer view\n");
    return ok;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir(argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                  : juce::File::getCurrentWorkingDirectory());
    const bool eqOnly = argc > 2 && juce::String(argv[2]) == "--eq-only";
    dir.createDirectory();

    SpaceReverbProcessor proc;
    proc.setPlayConfigDetails(2, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    pump(proc, 20000);
    if (auto s = proc.getVisualSnapshot())
        for (const auto& w : s->warnings) std::printf("engine note: %s\n", w.c_str());

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    pump(proc, 2000);
    bool ok = save(*ed, dir.getChildFile("editor_basic.png"));
    ok = checkPresetMenu(*ed) && ok;
    if (eqOnly) {
        ok = eqShots(proc, *ed, dir) && ok;
        ed.reset();
        return ok ? 0 : 1;
    }

    auto* editor = dynamic_cast<SpaceReverbEditor*>(ed.get());
    if (editor == nullptr) { std::printf("FAILED: editor type\n"); return 1; }

    // A/B comparison and undo (functional checks of the new top bar).
    {
        const float wet0 = proc.state.getRawParameterValue(pid::wet)->load();
        proc.selectComparisonSlot(1);
        setParam(proc, pid::wet, -20.0f);
        pump(proc, 300);
        proc.selectComparisonSlot(0);
        pump(proc, 300);
        const float wetA = proc.state.getRawParameterValue(pid::wet)->load();
        proc.selectComparisonSlot(1);
        pump(proc, 300);
        const float wetB = proc.state.getRawParameterValue(pid::wet)->load();
        proc.selectComparisonSlot(0);
        pump(proc, 300);
        const bool abOk = std::abs(wetA - wet0) < 0.05f && std::abs(wetB + 20.0f) < 0.05f;
        std::printf("A/B: A wet %.1f dB (expected %.1f), B wet %.1f dB (expected -20.0): %s\n", wetA, wet0, wetB, abOk ? "OK" : "FAILED");
        ok = abOk && ok;

        const float len0 = proc.state.getRawParameterValue(pid::length)->load();
        proc.undoManager.beginNewTransaction();
        setParam(proc, pid::length, 13.0f);
        pump(proc, 300);
        proc.undoManager.beginNewTransaction();
        const bool undone = proc.undoManager.undo();
        pump(proc, 300);
        const float len1 = proc.state.getRawParameterValue(pid::length)->load();
        const bool undoOk = undone && std::abs(len1 - len0) < 0.01f;
        std::printf("undo: length %.2f -> 13.00 -> %.2f m: %s\n", len0, len1, undoOk ? "OK" : "FAILED");
        ok = undoOk && ok;
        pump(proc, 20000);
    }

    editor->setLearnMode(true);
    pump(proc, 500);
    ok = save(*ed, dir.getChildFile("editor_learn_mode.png")) && ok;
    editor->setLearnMode(false);

    setParam(proc, pid::length, 24.0f);
    setParam(proc, pid::width, 16.0f);
    setParam(proc, pid::height, 9.0f);
    editor->setAdvanced(true);
    editor->setAnalysisExpanded(true);
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_advanced.png")) && ok;
    editor->setAdvanced(false);
    editor->setAnalysisExpanded(false);

    editor->selectBlock(ui::SignalChain::Mix);
    pump(proc, 500);
    ok = save(*ed, dir.getChildFile("editor_mix.png")) && ok;
    editor->selectBlock(ui::SignalChain::Space);

    // Gas: helium with 30 % air admixture.
    setParam(proc, pid::medium, 2.0f);
    setParam(proc, pid::admixture, 1.0f);
    setParam(proc, pid::admixtureFraction, 30.0f);
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_gas.png")) && ok;
    setParam(proc, pid::admixtureFraction, 0.0f);
    setParam(proc, pid::admixture, 0.0f);

    setParam(proc, pid::medium, 1.0f);
    pump(proc, 5000);
    ok = save(*ed, dir.getChildFile("editor_vacuum.png")) && ok;
    setParam(proc, pid::medium, 0.0f);

    // Liquids: water with a free surface (pool), sea water (salinity shown), liquid nitrogen (temperature in C).
    setParam(proc, pid::liquid, 1.0f);
    setParam(proc, pid::freeSurface, 1.0f);
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_liquid_water.png")) && ok;
    setParam(proc, pid::liquid, 2.0f);
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_liquid_sea.png")) && ok;
    setParam(proc, pid::liquid, 4.0f);
    setParam(proc, pid::freeSurface, 0.0f);
    pump(proc, 60000);
    ok = save(*ed, dir.getChildFile("editor_liquid_nitrogen.png")) && ok;
    setParam(proc, pid::liquid, 0.0f);

    // Reverb longer than the 15 s IR limit (large concrete hall): the status line says the tail is cut.
    {
        const auto& lib = space::materials::MaterialLibrary::builtin();
        const char* ids[] = {pid::length, pid::width, pid::height, pid::walls, pid::floorMat, pid::ceiling};
        float saved[6];
        for (int i = 0; i < 6; ++i) saved[i] = proc.state.getRawParameterValue(ids[i])->load();
        const auto concrete = static_cast<float>(lib.indexOf("concrete_smooth"));
        setParam(proc, pid::length, 50.0f); setParam(proc, pid::width, 40.0f); setParam(proc, pid::height, 25.0f);
        setParam(proc, pid::walls, concrete); setParam(proc, pid::floorMat, concrete); setParam(proc, pid::ceiling, concrete);
        pump(proc, 60000);
        if (auto s = proc.getVisualSnapshot())
            for (const auto& w : s->warnings) std::printf("engine note (concrete hall): %s\n", w.c_str());
        ok = save(*ed, dir.getChildFile("editor_truncated.png")) && ok;
        for (int i = 0; i < 6; ++i) setParam(proc, ids[i], saved[i]);
        pump(proc, 30000);
    }

    // Stage 6: room shapes (the SHAPE AND SIZE section shows the shape controls of each shape).
    struct ShapeShot { int kind; const char* file; float L, W, H; };
    const ShapeShot shots[] = {{2, "shape_irregular", 20, 14, 9}, {4, "shape_vaulted", 24, 14, 14}, {6, "shape_cathedral", 40, 20, 22},
                               {7, "shape_concert_hall", 36, 22, 17}, {8, "shape_industrial", 40, 24, 12}, {5, "shape_tunnel", 40, 8, 6},
                               {10, "shape_dome", 20, 20, 16}, {12, "shape_sphere", 16, 16, 16}};
    for (const auto& sh : shots) {
        setParam(proc, pid::length, sh.L);
        setParam(proc, pid::width, sh.W);
        setParam(proc, pid::height, sh.H);
        setParam(proc, pid::shape, static_cast<float>(sh.kind));
        pump(proc, 60000);
        if (auto s = proc.getVisualSnapshot())
            std::printf("%s: V = %.1f m3, %zu arrivals, %d warnings\n", sh.file, s->volume, s->arrivals.size(), static_cast<int>(s->warnings.size()));
        ok = save(*ed, dir.getChildFile(juce::String(sh.file) + ".png")) && ok;
    }

    // Presets and CREATIVE mode: a built-in creative preset, the CREATIVE tab, then PHYSICAL mode
    // with the creative tab still open (controls dimmed, explanation shown).
    setParam(proc, pid::medium, 0.0f);
    {
        const auto& lib = proc.getPresets().builtins();
        const auto it = std::find_if(lib.begin(), lib.end(), [](const Preset& pr) { return pr.name == juce::String::fromUTF8("Gigantyczna kamienna komora"); });
        if (it != lib.end()) proc.getPresets().apply(*it); else ok = false;
    }
    if (!clickButton(*ed, juce::String::fromUTF8("KREATYWNY"))) ok = false;
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_creative.png")) && ok;
    setParam(proc, pid::mode, 0.0f);
    pump(proc, 30000);
    ok = save(*ed, dir.getChildFile("editor_creative_in_physical_mode.png")) && ok;

    // LIQUID WAVE GENERATOR page: off (surface shown, not modulating), then four sources running
    // with audio processed, so the scope and the meters show the real modulation.
    editor->selectBlock(ui::SignalChain::Waves);
    pump(proc, 1500);
    ok = save(*ed, dir.getChildFile("waves_off.png")) && ok;
    {
        auto setW = [&](const juce::String& id, float v) { auto* prm = proc.state.getParameter(id); prm->setValueNotifyingHost(prm->convertTo0to1(v)); };
        setW(wpid::enabled, 1.0f);
        const int types[] = {1, 2, 6, 4};
        for (int i = 0; i < 4; ++i) { setW(wpid::source(i, "enabled"), 1.0f); setW(wpid::source(i, "type"), static_cast<float>(types[i])); }
        setW(wpid::modBrightness, 6.0f);
        setW(wpid::modDelay, 12.0f);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        juce::Random rnd(3);
        for (int k = 0; k < 400; ++k) {   // ~4 s of audio, interleaved with the editor's timer
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) buf.setSample(c, i, 0.2f * (rnd.nextFloat() * 2.0f - 1.0f));
            proc.processBlock(buf, midi);
            if (k % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
        }
        ok = save(*ed, dir.getChildFile("waves_on.png")) && ok;
        editor->setAdvanced(true);
        clickButton(*ed, juce::String::fromUTF8("● FALA 3"));
        for (int k = 0; k < 100; ++k) {
            proc.processBlock(buf, midi);
            if (k % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
        }
        ok = save(*ed, dir.getChildFile("waves_advanced_source3.png")) && ok;
        editor->setAdvanced(false);
        editor->selectBlock(ui::SignalChain::Space);
        pump(proc, 500);
        ok = save(*ed, dir.getChildFile("waves_back_to_room.png")) && ok;
    }
    ok = eqShots(proc, *ed, dir) && ok;

    ed.reset();
    proc.releaseResources();
    return ok ? 0 : 1;
}
