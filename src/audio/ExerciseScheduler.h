#pragma once

#include "../model/VocalModels.h"
#include "PianoGuideSynth.h"
#include <juce_core/juce_core.h>
#include <vector>

namespace vt
{

enum class PracticeMode
{
    FreeSing = 0,
    Routine = 1,
    SingleExercise = 2
};

struct TargetNoteVisual
{
    double startRelSec = 0.0; // Relative to "now" (0.0 = playhead; negative = past; positive = future)
    double endRelSec = 0.0;
    double startMidi = 60.0;
    double endMidi = 60.0;
    bool isChordCue = false;
    bool isGlide = false;
    bool isStaccato = false;
    int keyRootMidi = 60;
};

struct SchedulerSnapshot
{
    PracticeMode mode = PracticeMode::FreeSing;
    bool playing = false;
    bool completed = false;

    juce::String routineName;
    juce::String exerciseName;
    juce::String syllableCue;
    juce::String techniqueTip;

    int exerciseIndex = 0;
    int totalExercises = 0;
    int keyIndex = 0;
    int totalKeys = 0;
    int currentRootMidi = 60;

    double currentBpm = 105.0;
    double activeTargetMidi = 0.0; // 0.0 if resting or chord cue
    bool hasActiveTarget = false;
    bool inChordCue = false;

    double elapsedSeconds = 0.0;
    double totalEstimatedSeconds = 0.0;

    std::vector<TargetNoteVisual> visibleTargets;
};

class ExerciseScheduler
{
public:
    ExerciseScheduler() = default;

    void setProfile(const UserProfile& p);

    void loadFreeSing();
    void loadSingleExercise(const Exercise& ex);
    void loadRoutine(const Routine& routine, const std::vector<Exercise>& allExercises);

    void play();
    void pause();
    void togglePlayPause();
    void stop(PianoGuideSynth* synth = nullptr);

    void repeatCurrentKey(PianoGuideSynth* synth = nullptr);
    void stepKeyDelta(int delta, PianoGuideSynth* synth = nullptr);
    void stepExerciseDelta(int delta, PianoGuideSynth* synth = nullptr);
    void setBpm(double newBpm);
    void setLoopSingleExercise(bool shouldLoop);

    // Advance playback on the audio thread (or in unit tests) and trigger PianoGuideSynth events
    void advance(int numSamples, double sampleRate, PianoGuideSynth& synth);

    // Build thread-safe UI snapshot including target notes within [-pastSec, +futureSec]
    SchedulerSnapshot getSnapshot(double pastSec = 5.0, double futureSec = 5.0) const;

private:
    struct CompiledExercise
    {
        Exercise exercise;
        double bpm = 105.0;
        std::vector<int> rootSequence;
        double totalBeatsPerKey = 7.0;
    };

    mutable juce::SpinLock lock;

    UserProfile profile;
    PracticeMode mode = PracticeMode::FreeSing;
    juce::String routineName;
    std::vector<CompiledExercise> queue;

    bool playing = false;
    bool completed = false;
    bool loopSingleExercise = false;

    int exerciseIndex = 0;
    int keyIndex = 0;
    double beatInKey = 0.0;
    double elapsedSeconds = 0.0;

    // Track currently triggered notes so we send clean note-offs
    int activeChordPhase = 0; // 0 = none, 1 = opening/next-key chord, 2 = closing/last-note chord
    std::vector<int> activeChordNotes;
    int activeNoteStepIndex = -1;
    int activeNoteMidi = -1;
    bool activeNoteReleasedEarly = false;

    void releaseActiveNotes(PianoGuideSynth& synth);
    void resetCurrentKeyState(PianoGuideSynth* synth);
    void rebuildRootSequencesLocked();
    double computeTotalEstimatedSecondsLocked() const;
    void triggerForCurrentBeatLocked(double prevBeat, double currBeat, PianoGuideSynth& synth);
    void appendKeyVisualsLocked(const CompiledExercise& ce,
                                int kIdx,
                                double keyStartRelSec,
                                double pastSec,
                                double futureSec,
                                std::vector<TargetNoteVisual>& out) const;
};

} // namespace vt
