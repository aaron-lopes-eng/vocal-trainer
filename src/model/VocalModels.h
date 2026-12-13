#pragma once

#include <juce_core/juce_core.h>
#include "Localization.h"
#include <vector>
#include <cmath>

namespace vt
{

inline double midiToHz(double midiNote)
{
    return 440.0 * std::pow(2.0, (midiNote - 69.0) / 12.0);
}

inline double hzToMidi(double hz)
{
    if (hz <= 0.0)
        return 0.0;
    return 69.0 + 12.0 * std::log2(hz / 440.0);
}

juce::String midiToNoteName(int midiNote);
int noteNameToMidi(const juce::String& name, int fallback = 60);
juce::String formatDuration(double totalSeconds);

struct NoteStep
{
    int semitoneOffset = 0;      // Relative to current root key; <= -100 denotes a rest
    double durationBeats = 0.5;
    bool isGlide = false;
    bool isStaccato = false;

    bool isRest() const noexcept { return semitoneOffset <= -100; }
};

enum class ProgressionMode
{
    UpThenDown = 0,
    AscendingOnly = 1,
    DescendingOnly = 2,
    SingleKey = 3
};

struct Exercise
{
    juce::String id;
    juce::String name;
    juce::String syllableCue;
    juce::String techniqueTip;
    std::vector<NoteStep> notes;
    double defaultBpm = 105.0;
    bool playChordCue = true;
    double chordCueBeats = 1.0;
    double restBetweenKeysBeats = 1.0;
    ProgressionMode progression = ProgressionMode::UpThenDown;
    int rangeTrimLow = 0;   // Semitones above user's lowMidiNote
    int rangeTrimHigh = 0;  // Semitones below user's highMidiNote
    int stepSemitones = 1;  // Usually 1 (chromatic)
    bool isBuiltIn = false;

    int minSemitoneOffset() const noexcept;
    int maxSemitoneOffset() const noexcept;
    double patternBeats() const noexcept;
    double totalBeatsPerKey() const noexcept;
};

struct RoutineStep
{
    juce::String exerciseId;
    double bpmOverride = 0.0;       // <= 0 means use exercise default
    int rangeTrimLowOverride = -1;  // < 0 means use exercise default
    int rangeTrimHighOverride = -1; // < 0 means use exercise default
};

struct Routine
{
    juce::String id;
    juce::String name;
    juce::String description;
    std::vector<RoutineStep> steps;
    bool isBuiltIn = false;
};

enum class InputChannelMode
{
    StereoSum = 0,
    LeftOnly = 1,
    RightOnly = 2
};

struct VoiceTypePreset
{
    juce::String name;
    int lowMidi;
    int highMidi;
    int passaggio1Midi;
    int passaggio2Midi;
};

struct SongItem
{
    juce::String id;
    juce::String title;
    juce::String filePath;
    juce::String sourceUrl;
    juce::String notes;
    float preferredTranspose = 0.0f;
    double preferredSpeed = 1.0;
    int scaleRootPitchClass = -1; // -1 = Off, 0..11 = C..B
    bool scaleIsMinor = false;
};

struct TakeItem
{
    juce::String id;
    juce::String name;
    juce::String contextLabel;
    juce::String wavFilePath;
    double durationSeconds = 0.0;
    double inTunePercent = 0.0;
    double avgBiasCents = 0.0;
    juce::String createdIso;

    // Optional synced backing track metadata (dry mic WAV only, track played alongside on review)
    juce::String backingFilePath;
    double backingStartSeconds = 0.0;
    float backingTranspose = 0.0f;
    double backingSpeed = 1.0;
};

struct UserProfile
{
    juce::String voiceTypeName = "Baritone / Tenor";
    int lowMidiNote = 45;     // A2
    int highMidiNote = 69;    // A4
    int passaggio1Midi = 59;  // B3
    int passaggio2Midi = 64;  // E4
    float noiseGateDb = -46.0f;
    float inputGainDb = 0.0f;
    float guideVolume = 0.65f;
    float backingVolume = 0.75f;
    bool monitorDry = false;
    InputChannelMode inputChannelMode = InputChannelMode::StereoSum;
    Language language = Language::Auto;
    juce::String lastSelectedRoutineId = "routine_10min";
    juce::String lessonNotes;
};

std::vector<VoiceTypePreset> getVoiceTypePresets();

// Compute the exact sequence of root MIDI notes for an exercise given a profile and optional overrides.
std::vector<int> computeExerciseRootSequence(const Exercise& ex,
                                             const UserProfile& profile,
                                             int trimLowOverride = -1,
                                             int trimHighOverride = -1);

double estimateExerciseDurationSeconds(const Exercise& ex,
                                       const UserProfile& profile,
                                       double bpmOverride = 0.0,
                                       int trimLowOverride = -1,
                                       int trimHighOverride = -1);

double estimateRoutineDurationSeconds(const Routine& routine,
                                      const std::vector<Exercise>& exercises,
                                      const UserProfile& profile);

// JSON serialization helpers
juce::var noteStepToVar(const NoteStep& s);
NoteStep noteStepFromVar(const juce::var& v);

juce::var exerciseToVar(const Exercise& ex);
Exercise exerciseFromVar(const juce::var& v);

juce::var routineToVar(const Routine& r);
Routine routineFromVar(const juce::var& v);

juce::var profileToVar(const UserProfile& p);
UserProfile profileFromVar(const juce::var& v);

juce::var songItemToVar(const SongItem& s);
SongItem songItemFromVar(const juce::var& v);

juce::var takeItemToVar(const TakeItem& t);
TakeItem takeItemFromVar(const juce::var& v);

} // namespace vt
