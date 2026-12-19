#include "Presets.h"
#include "wave/WaveParameters.h"
#include "eq/EqParameters.h"
#include "SceneParameters.h"
#include <BinaryData.h>
#include <algorithm>

namespace spacereverb {

namespace {
const juce::Identifier kPresetProperty{"preset"};

/** Stable keys of a choice parameter, or nullptr if it is stored as an index. */
const juce::StringArray* keysFor(const juce::String& id) {
    if (id == pid::medium) return &mediumKeys();
    if (id == pid::admixture) return &admixtureKeys();
    if (id == pid::liquid) return &liquidKeys();
    if (id == pid::walls || id == pid::floorMat || id == pid::ceiling) return &materialKeys();
    if (id == pid::shape) { // geometry::ShapeKind order
        static const juce::StringArray k{"box", "cube", "irregular", "rounded_box", "vaulted_hall", "tunnel", "cathedral",
                                         "concert_hall", "industrial_hall", "cylinder", "dome", "ellipsoid", "sphere"};
        return &k;
    }
    if (id == pid::mode) {
        static const juce::StringArray k{"physical", "creative"};
        return &k;
    }
    return nullptr;
}

bool isWallOverride(const juce::String& id) {
    return id == pid::wallFront || id == pid::wallBack || id == pid::wallLeft || id == pid::wallRight;
}

juce::String sanitizeFileName(const juce::String& name) {
    return juce::File::createLegalFileName(name.trim()).replaceCharacters("./\\", "___");
}
} // namespace

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s) : state(s) {
    // Two built-in libraries, in this order: the spaces (builtin.json) and the instrument library
    // (instrumenty.json, presets designed for vocals, drums, guitars, bass, keys, strings and effects).
    const std::pair<const char*, int> libraries[] = {{BinaryData::builtin_json, BinaryData::builtin_jsonSize},
                                                     {BinaryData::instrumenty_json, BinaryData::instrumenty_jsonSize}};
    int library = 0;
    for (const auto& [data, size] : libraries) {
        const auto parsed = juce::JSON::parse(juce::String::fromUTF8(data, size));
        if (auto* arr = parsed.getProperty("presets", {}).getArray())
            for (const auto& v : *arr) {
                Preset p;
                if (!fromJson(v, p)) continue;
                p.builtin = true;
                p.library = library;
                builtinPresets.push_back(std::move(p));
            }
        ++library;
    }
    rescan();
}

bool PresetManager::isPresetParameter(const juce::String& id) {
    // The wave generator is a performance effect, not part of the space: presets keep it as it is.
    return id != pid::dry && id != pid::wet && id != pid::quality && !isWaveParameter(id);
}

juce::File PresetManager::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("SPACE").getChildFile("SPACE REVERB").getChildFile(juce::String::fromUTF8("Presety"));
}

void PresetManager::rescan() {
    userPresets.clear();
    const auto dir = userFolder();
    if (!dir.isDirectory()) return;
    for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.spacepreset")) {
        Preset p;
        if (!fromJson(juce::JSON::parse(f.loadFileAsString()), p)) continue;
        p.builtin = false;
        p.file = f;
        if (p.name.isEmpty()) p.name = f.getFileNameWithoutExtension();
        p.category = juce::String::fromUTF8("Moje presety");
        userPresets.push_back(std::move(p));
    }
    std::sort(userPresets.begin(), userPresets.end(), [](const Preset& a, const Preset& b) { return a.name.compareNatural(b.name) < 0; });
}

juce::var PresetManager::encode(juce::RangedAudioParameter& p) const {
    const juce::String id = p.getParameterID();
    const float plain = p.convertFrom0to1(p.getValue());
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(&p)) {
        const int index = c->getIndex();
        if (isWallOverride(id)) return index == 0 ? juce::var("same") : juce::var(materialKeys()[index - 1]);
        if (const auto* keys = keysFor(id)) return keys->getReference(juce::jlimit(0, keys->size() - 1, index));
        return index;
    }
    if (dynamic_cast<juce::AudioParameterBool*>(&p) != nullptr) return plain > 0.5f;
    return juce::var(static_cast<double>(plain));
}

bool PresetManager::decode(juce::RangedAudioParameter& p, const juce::var& v, float& plain) const {
    const juce::String id = p.getParameterID();
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(&p)) {
        int index = -1;
        if (v.isString()) {
            const auto key = v.toString();
            if (isWallOverride(id)) index = key == "same" ? 0 : (materialKeys().indexOf(key) >= 0 ? materialKeys().indexOf(key) + 1 : -1);
            else if (const auto* keys = keysFor(id)) index = keys->indexOf(key);
        } else if (v.isInt() || v.isDouble() || v.isInt64()) {
            index = static_cast<int>(v);
        }
        if (index < 0 || index >= c->choices.size()) return false; // unknown key (e.g. a removed material): keep default
        plain = static_cast<float>(index);
        return true;
    }
    if (v.isBool() || v.isInt() || v.isDouble() || v.isInt64()) {
        plain = p.getNormalisableRange().snapToLegalValue(static_cast<float>(static_cast<double>(v)));
        return true;
    }
    return false;
}

bool PresetManager::isKnownValue(const juce::String& id, const juce::var& v) const {
    auto* p = state.getParameter(id);
    float plain = 0.0f;
    return p != nullptr && decode(*p, v, plain);
}

void PresetManager::apply(const Preset& preset) {
    if (onBeforeApply) onBeforeApply();
    for (auto* base : state.processor.getParameters()) {
        auto* p = dynamic_cast<juce::RangedAudioParameter*>(base);
        if (p == nullptr || !isPresetParameter(p->getParameterID())) continue;
        const auto* v = preset.values.getVarPointer(p->getParameterID());
        // The equalizers are a mixing tool, not part of a space: a preset without EQ values (all
        // built-in ones, older user presets) leaves the current EQ as it is.
        if (v == nullptr && eq::isEqParameter(p->getParameterID())) continue;
        float plain = p->convertFrom0to1(p->getDefaultValue());
        if (v != nullptr) decode(*p, *v, plain);
        const float norm = p->convertTo0to1(plain);
        if (std::abs(p->getValue() - norm) > 1e-7f) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(norm);
            p->endChangeGesture();
        }
    }
    state.state.setProperty(kPresetProperty, preset.name, nullptr);
}

Preset PresetManager::capture(const juce::String& name) const {
    Preset p;
    p.name = name;
    for (auto* base : state.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(base))
            if (isPresetParameter(rp->getParameterID())) p.values.set(rp->getParameterID(), encode(*rp));
    return p;
}

juce::String PresetManager::toJson(const Preset& p) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("format", "space-reverb-preset");
    obj->setProperty("version", 1);
    obj->setProperty("name", p.name);
    if (p.description.isNotEmpty()) obj->setProperty("description", p.description);
    auto* values = new juce::DynamicObject();
    for (const auto& nv : p.values) values->setProperty(nv.name, nv.value);
    obj->setProperty("values", juce::var(values));
    return juce::JSON::toString(juce::var(obj));
}

bool PresetManager::fromJson(const juce::var& v, Preset& out) {
    auto* obj = v.getDynamicObject();
    if (obj == nullptr) return false;
    auto* values = obj->getProperty("values").getDynamicObject();
    if (values == nullptr) return false;
    out.name = obj->getProperty("name").toString();
    out.category = obj->getProperty("category").toString();
    out.description = obj->getProperty("description").toString();
    // Optional "purpose" (what the preset is for) is shown with the description.
    const auto purpose = obj->getProperty("purpose").toString();
    if (purpose.isNotEmpty()) out.description << (out.description.isNotEmpty() ? "\n" : "") << juce::String::fromUTF8("Przeznaczenie: ") << purpose;
    out.values = values->getProperties();
    return out.name.isNotEmpty() || out.values.size() > 0;
}

bool PresetManager::userPresetExists(const juce::String& name) const {
    return userFolder().getChildFile(sanitizeFileName(name) + ".spacepreset").existsAsFile();
}

juce::String PresetManager::saveUser(const juce::String& rawName) {
    const auto name = rawName.trim();
    if (name.isEmpty()) return juce::String::fromUTF8("Podaj nazwę presetu.");
    const auto dir = userFolder();
    if (!dir.isDirectory() && !dir.createDirectory()) return juce::String::fromUTF8("Nie można utworzyć folderu presetów: ") + dir.getFullPathName();
    const auto file = dir.getChildFile(sanitizeFileName(name) + ".spacepreset");
    if (!file.replaceWithText(toJson(capture(name)), false, false, "\n"))
        return juce::String::fromUTF8("Nie można zapisać pliku: ") + file.getFullPathName();
    state.state.setProperty(kPresetProperty, name, nullptr);
    rescan();
    return {};
}

bool PresetManager::deleteUser(const Preset& p) {
    if (p.builtin || !p.file.existsAsFile()) return false;
    const bool ok = p.file.deleteFile();
    if (ok && currentName() == p.name) state.state.removeProperty(kPresetProperty, nullptr);
    rescan();
    return ok;
}

juce::String PresetManager::currentName() const { return state.state.getProperty(kPresetProperty).toString(); }

const Preset* PresetManager::find(const juce::String& name) const {
    // User presets first: a user preset with the name of a built-in one is the one the user saved last.
    for (const auto& p : userPresets) if (p.name == name) return &p;
    for (const auto& p : builtinPresets) if (p.name == name) return &p;
    return nullptr;
}

bool PresetManager::isModified() const {
    const auto* p = find(currentName());
    if (p == nullptr) return false;
    for (auto* base : state.processor.getParameters()) {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*>(base);
        if (rp == nullptr || !isPresetParameter(rp->getParameterID())) continue;
        const auto* v = p->values.getVarPointer(rp->getParameterID());
        if (v == nullptr && eq::isEqParameter(rp->getParameterID())) continue; // EQ not stored: not part of it
        float plain = rp->convertFrom0to1(rp->getDefaultValue());
        if (v != nullptr) decode(*rp, *v, plain);
        if (std::abs(rp->getValue() - rp->convertTo0to1(plain)) > 1e-4f) return true;
    }
    return false;
}

} // namespace spacereverb
