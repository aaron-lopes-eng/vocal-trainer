#pragma once

#include <juce_core/juce_core.h>

namespace vt
{

enum class Language
{
    Auto = 0,
    EnUS = 1,
    PtBR = 2
};

// Always construct juce::String from UTF-8 literals safely (avoids Latin-1 mojibake on Windows)
inline juce::String u8(const char* utf8Text)
{
    return juce::String::fromUTF8(utf8Text);
}

class Localization
{
public:
    static Localization& get();

    // Detect OS locale via JUCE SystemStats (pt / pt-BR -> PtBR, otherwise EnUS)
    static Language detectSystemLanguage();

    void setLanguagePreference(Language pref);
    Language getLanguagePreference() const noexcept { return preference; }
    Language getActiveLanguage() const noexcept { return activeLanguage; }

    // Translate UI / preset string key into active language (UTF-8 safe)
    juce::String text(const char* key) const;

    // Convenience helper for formatting durations with localized units if needed
    juce::String formatRoutineMeta(double estSeconds, size_t stepCount, bool isBuiltIn) const;

    static juce::String languageToCode(Language lang);
    static Language languageFromCode(const juce::String& code);

private:
    Localization();

    Language preference = Language::Auto;
    Language activeLanguage = Language::EnUS;
};

// Shorthand translation call
inline juce::String tr(const char* key)
{
    return Localization::get().text(key);
}

} // namespace vt
