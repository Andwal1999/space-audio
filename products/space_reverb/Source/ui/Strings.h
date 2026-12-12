#pragma once
#include <juce_core/juce_core.h>

namespace spacereverb::i18n {

/**
 * Minimal translation layer for every text the user reads. Polish is the default language.
 * Keys are stable identifiers (or the English text); a missing translation falls back to English,
 * and an unknown key is returned unchanged, so names that come from the engine or from other
 * modules (new materials, new gases) still show up, just untranslated.
 */
enum class Language { Polish, English };

void setLanguage(Language l);
Language language();

/** Translated text for a key (UTF-8). */
juce::String tr(const char* key);
/** Translated text for a key, with %1, %2 ... replaced by the arguments. */
juce::String trf(const char* key, std::initializer_list<juce::String> args);
/** Number formatted for the current language (decimal comma in Polish). Non-finite -> en dash. */
juce::String number(double v, int decimals);
/** Translate a name that may or may not be in the table (material and medium names from parameters). */
juce::String trName(const juce::String& englishName);

} // namespace spacereverb::i18n
