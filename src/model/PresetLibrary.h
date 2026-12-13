#pragma once

#include "VocalModels.h"
#include <vector>

namespace vt
{

class PresetLibrary
{
public:
    PresetLibrary();

    // Load/save from explicit file (for tests) or default %APPDATA%/VocalTrainer/library.json
    static juce::File getDefaultStorageFile();
    bool loadFromFile(const juce::File& file);
    bool saveToFile(const juce::File& file) const;

    bool loadDefault();
    bool saveDefault() const;

    void populateBuiltInDefaults();
    void refreshBuiltInLocalization();

    const std::vector<Exercise>& getExercises() const noexcept { return exercises; }
    const std::vector<Routine>& getRoutines() const noexcept { return routines; }
    const UserProfile& getProfile() const noexcept { return profile; }
    UserProfile& getProfile() noexcept { return profile; }

    const Exercise* findExercise(const juce::String& id) const noexcept;
    const Routine* findRoutine(const juce::String& id) const noexcept;

    void upsertExercise(const Exercise& ex);
    bool deleteExercise(const juce::String& id);

    void upsertRoutine(const Routine& routine);
    bool deleteRoutine(const juce::String& id);

    void setProfile(const UserProfile& p) { profile = p; }

    static juce::String generateUniqueId(const juce::String& prefix);

private:
    std::vector<Exercise> exercises;
    std::vector<Routine> routines;
    UserProfile profile;

    void ensureBuiltInsPresent();
};

} // namespace vt
