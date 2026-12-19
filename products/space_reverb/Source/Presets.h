#pragma once
#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace spacereverb {

/**
 * One preset: a complete description of the space (geometry, materials, medium, temperature,
 * pressure, source and listener positions, mode and creative values). Values are stored in
 * parameter units, choices as stable keys (material ids, gas keys), so presets survive new
 * materials, new gases and new parameters: a parameter missing from a preset takes its default.
 * Presets never change Dry / Wet or the simulation quality (they are part of the session, not of the space).
 */
struct Preset {
    juce::String name;
    juce::String category;
    juce::String description;
    bool builtin = false;
    int library = 0;              ///< built-in library: 0 = spaces (builtin.json), 1 = instruments
    juce::File file;              ///< user presets only
    juce::NamedValueSet values;   ///< parameter id -> number, bool or key string
};

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state);

    /** Built-in presets (data/presets/builtin.json), in library order. */
    const std::vector<Preset>& builtins() const { return builtinPresets; }
    /** User presets found in userFolder(), sorted by name. Re-scanned by rescan(). */
    const std::vector<Preset>& user() const { return userPresets; }
    void rescan();

    /** %APPDATA%/SPACE/SPACE REVERB/Presety on Windows (user application data elsewhere). */
    static juce::File userFolder();

    /** Message thread: set every preset parameter (missing ones to their default) and remember the name. */
    void apply(const Preset& p);
    /** Called at the start of apply(), before any parameter changes (the processor: spill-over hand-over). */
    std::function<void()> onBeforeApply;
    /** The current parameter values as a preset (all preset parameters). */
    Preset capture(const juce::String& name) const;
    /** Write a user preset (overwrites a file of the same name). Returns the error text, empty on success. */
    juce::String saveUser(const juce::String& name);
    bool deleteUser(const Preset& p);
    bool userPresetExists(const juce::String& name) const;

    /** Name of the last applied or saved preset (stored in the plugin state), empty if none. */
    juce::String currentName() const;
    /** True when the parameters no longer match the last applied preset. */
    bool isModified() const;
    const Preset* find(const juce::String& name) const;

    /** Parameters that presets store (everything except Dry, Wet and quality). */
    static bool isPresetParameter(const juce::String& id);

    /** True when the value is valid for the parameter (known key or number). */
    bool isKnownValue(const juce::String& id, const juce::var& v) const;

    /** JSON text of a preset (the format of user preset files). */
    static juce::String toJson(const Preset& p);
    /** Parse built-in or user preset JSON; returns false on malformed input. */
    static bool fromJson(const juce::var& v, Preset& out);

private:
    juce::var encode(juce::RangedAudioParameter& p) const;
    bool decode(juce::RangedAudioParameter& p, const juce::var& v, float& plain) const;

    juce::AudioProcessorValueTreeState& state;
    std::vector<Preset> builtinPresets, userPresets;
};

} // namespace spacereverb
