#include "ExerciseScheduler.h"
#include <algorithm>
#include <cmath>

namespace vt
{

void ExerciseScheduler::setProfile(const UserProfile& p)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    profile = p;
    rebuildRootSequencesLocked();
}

void ExerciseScheduler::rebuildRootSequencesLocked()
{
    for (auto& ce : queue)
    {
        ce.rootSequence = computeExerciseRootSequence(ce.exercise, profile);
        ce.totalBeatsPerKey = ce.exercise.totalBeatsPerKey();
    }
    if (!queue.empty())
    {
        exerciseIndex = std::clamp(exerciseIndex, 0, static_cast<int>(queue.size()) - 1);
        const int maxKey = std::max(0, static_cast<int>(queue[static_cast<size_t>(exerciseIndex)].rootSequence.size()) - 1);
        keyIndex = std::clamp(keyIndex, 0, maxKey);
    }
}

void ExerciseScheduler::loadFreeSing()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    mode = PracticeMode::FreeSing;
    routineName = "Free Practice";
    queue.clear();
    playing = false;
    completed = false;
    exerciseIndex = 0;
    keyIndex = 0;
    beatInKey = 0.0;
    elapsedSeconds = 0.0;
    activeChordPhase = 0;
    activeChordNotes.clear();
    activeNoteStepIndex = -1;
    activeNoteMidi = -1;
}

void ExerciseScheduler::loadSingleExercise(const Exercise& ex)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    mode = PracticeMode::SingleExercise;
    routineName = "Single Exercise";
    queue.clear();

    CompiledExercise ce;
    ce.exercise = ex;
    ce.bpm = std::clamp(ex.defaultBpm, 30.0, 260.0);
    ce.rootSequence = computeExerciseRootSequence(ex, profile);
    ce.totalBeatsPerKey = ex.totalBeatsPerKey();
    queue.push_back(std::move(ce));

    playing = false;
    completed = false;
    exerciseIndex = 0;
    keyIndex = 0;
    beatInKey = 0.0;
    elapsedSeconds = 0.0;
    activeChordPhase = 0;
    activeChordNotes.clear();
    activeNoteStepIndex = -1;
    activeNoteMidi = -1;
}

void ExerciseScheduler::loadRoutine(const Routine& routine, const std::vector<Exercise>& allExercises)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    mode = PracticeMode::Routine;
    routineName = routine.name;
    queue.clear();

    for (const auto& step : routine.steps)
    {
        auto it = std::find_if(allExercises.begin(), allExercises.end(),
                               [&](const Exercise& e) { return e.id == step.exerciseId; });
        if (it == allExercises.end())
            continue;

        CompiledExercise ce;
        ce.exercise = *it;
        if (step.rangeTrimLowOverride >= 0)
            ce.exercise.rangeTrimLow = step.rangeTrimLowOverride;
        if (step.rangeTrimHighOverride >= 0)
            ce.exercise.rangeTrimHigh = step.rangeTrimHighOverride;

        ce.bpm = std::clamp((step.bpmOverride > 0.0) ? step.bpmOverride : it->defaultBpm, 30.0, 260.0);
        ce.rootSequence = computeExerciseRootSequence(ce.exercise, profile);
        ce.totalBeatsPerKey = ce.exercise.totalBeatsPerKey();
        queue.push_back(std::move(ce));
    }

    playing = false;
    completed = false;
    exerciseIndex = 0;
    keyIndex = 0;
    beatInKey = 0.0;
    elapsedSeconds = 0.0;
    activeChordPhase = 0;
    activeChordNotes.clear();
    activeNoteStepIndex = -1;
    activeNoteMidi = -1;
}

void ExerciseScheduler::play()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;

    if (completed)
    {
        completed = false;
        exerciseIndex = 0;
        keyIndex = 0;
        beatInKey = 0.0;
        elapsedSeconds = 0.0;
        activeNoteStepIndex = -1;
        activeNoteMidi = -1;
        activeChordPhase = 0;
        activeChordNotes.clear();
    }
    playing = true;
}

void ExerciseScheduler::pause()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
}

void ExerciseScheduler::togglePlayPause()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;
    if (playing)
    {
        playing = false;
    }
    else
    {
        if (completed)
        {
            completed = false;
            exerciseIndex = 0;
            keyIndex = 0;
            beatInKey = 0.0;
            elapsedSeconds = 0.0;
        }
        playing = true;
    }
}

void ExerciseScheduler::stop(PianoGuideSynth* synth)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
    completed = false;
    exerciseIndex = 0;
    keyIndex = 0;
    beatInKey = 0.0;
    elapsedSeconds = 0.0;
    resetCurrentKeyState(synth);
}

void ExerciseScheduler::repeatCurrentKey(PianoGuideSynth* synth)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;
    completed = false;
    beatInKey = 0.0;
    resetCurrentKeyState(synth);
}

void ExerciseScheduler::stepKeyDelta(int delta, PianoGuideSynth* synth)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;

    const auto& ce = queue[static_cast<size_t>(exerciseIndex)];
    const int maxKey = std::max(0, static_cast<int>(ce.rootSequence.size()) - 1);
    keyIndex = std::clamp(keyIndex + delta, 0, maxKey);
    completed = false;
    beatInKey = 0.0;
    resetCurrentKeyState(synth);
}

void ExerciseScheduler::stepExerciseDelta(int delta, PianoGuideSynth* synth)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;

    exerciseIndex = std::clamp(exerciseIndex + delta, 0, static_cast<int>(queue.size()) - 1);
    keyIndex = 0;
    completed = false;
    beatInKey = 0.0;
    resetCurrentKeyState(synth);
}

void ExerciseScheduler::setBpm(double newBpm)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (queue.empty())
        return;
    queue[static_cast<size_t>(exerciseIndex)].bpm = std::clamp(newBpm, 40.0, 220.0);
}

void ExerciseScheduler::setLoopSingleExercise(bool shouldLoop)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    loopSingleExercise = shouldLoop;
}

void ExerciseScheduler::releaseActiveNotes(PianoGuideSynth& synth)
{
    for (int n : activeChordNotes)
        synth.noteOff(n);
    activeChordNotes.clear();
    activeChordPhase = 0;

    if (activeNoteMidi >= 0)
    {
        synth.noteOff(activeNoteMidi);
        activeNoteMidi = -1;
    }
    activeNoteStepIndex = -1;
    activeNoteReleasedEarly = false;
}

void ExerciseScheduler::resetCurrentKeyState(PianoGuideSynth* synth)
{
    if (synth != nullptr)
    {
        releaseActiveNotes(*synth);
    }
    else
    {
        activeChordNotes.clear();
        activeChordPhase = 0;
        activeNoteMidi = -1;
        activeNoteStepIndex = -1;
        activeNoteReleasedEarly = false;
    }
}

void ExerciseScheduler::advance(int numSamples, double sampleRate, PianoGuideSynth& synth)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!playing || queue.empty() || numSamples <= 0 || sampleRate <= 0.0)
        return;

    const double dtSec = static_cast<double>(numSamples) / sampleRate;
    elapsedSeconds += dtSec;

    auto& ce = queue[static_cast<size_t>(exerciseIndex)];
    const double beatsPerSec = ce.bpm / 60.0;
    const double prevBeat = beatInKey;
    beatInKey += dtSec * beatsPerSec;

    triggerForCurrentBeatLocked(prevBeat, beatInKey, synth);

    // Advance to next key / next exercise when current key completes
    if (beatInKey >= ce.totalBeatsPerKey)
    {
        releaseActiveNotes(synth);
        beatInKey -= ce.totalBeatsPerKey;
        ++keyIndex;

        if (keyIndex >= static_cast<int>(ce.rootSequence.size()))
        {
            keyIndex = 0;
            if (mode == PracticeMode::SingleExercise && loopSingleExercise)
            {
                // Loop same exercise
            }
            else if (exerciseIndex + 1 < static_cast<int>(queue.size()))
            {
                ++exerciseIndex;
            }
            else
            {
                playing = false;
                completed = true;
                beatInKey = 0.0;
                return;
            }
        }

        // Trigger start of newly entered key immediately if beatInKey > 0
        triggerForCurrentBeatLocked(-0.0001, beatInKey, synth);
    }
}

void ExerciseScheduler::triggerForCurrentBeatLocked(double prevBeat, double currBeat, PianoGuideSynth& synth)
{
    const auto& ce = queue[static_cast<size_t>(exerciseIndex)];
    const auto& ex = ce.exercise;
    if (ce.rootSequence.empty())
        return;

    const int root = ce.rootSequence[static_cast<size_t>(std::clamp(keyIndex, 0, static_cast<int>(ce.rootSequence.size()) - 1))];
    const double chordEnd = ex.playChordCue ? ex.chordCueBeats : 0.0;
    const double patternEnd = chordEnd + ex.patternBeats();

    auto findFirstNoteOffset = [&]() -> int
    {
        for (const auto& n : ex.notes)
            if (!n.isRest())
                return n.semitoneOffset;
        return 0;
    };

    auto findLastNoteOffset = [&]() -> int
    {
        for (auto it = ex.notes.rbegin(); it != ex.notes.rend(); ++it)
            if (!it->isRest())
                return it->semitoneOffset;
        return 0;
    };

    auto playTriad = [&](int chordRootMidi, float velocity)
    {
        for (int n : activeChordNotes)
            synth.noteOff(n);
        activeChordNotes.clear();

        const int clampedRoot = std::clamp(chordRootMidi, 36, 84);
        const int triad[3] = { clampedRoot, clampedRoot + 4, clampedRoot + 7 };
        for (int n : triad)
        {
            synth.noteOn(n, velocity, false);
            activeChordNotes.push_back(n);
        }
    };

    auto releaseChord = [&]()
    {
        for (int n : activeChordNotes)
            synth.noteOff(n);
        activeChordNotes.clear();
        activeChordPhase = 0;
    };

    // 1. Opening / Next-Key Anchor Chord (localizes singer on incoming key before singing)
    if (ex.playChordCue && chordEnd > 0.0)
    {
        const double openRelease = chordEnd * 0.84;
        if (activeChordPhase != 1 && currBeat >= 0.0 && currBeat < openRelease && prevBeat <= 0.12)
        {
            const int firstOff = findFirstNoteOffset();
            const int mod12 = ((firstOff % 12) + 12) % 12;
            const bool inRootTriad = (mod12 == 0 || mod12 == 4 || mod12 == 7);
            const int openingChordRoot = inRootTriad ? root : (root + firstOff);
            playTriad(openingChordRoot, 0.50f);
            activeChordPhase = 1;
        }
        else if (activeChordPhase == 1 && currBeat >= openRelease)
        {
            releaseChord();
        }
    }

    // 2. Melodic pattern notes
    double cursor = chordEnd;
    int matchedIdx = -1;
    double noteLocalProgress = 0.0;
    double noteDur = 0.5;

    for (size_t i = 0; i < ex.notes.size(); ++i)
    {
        const double dur = std::max(0.05, ex.notes[i].durationBeats);
        if (currBeat >= cursor && currBeat < cursor + dur)
        {
            matchedIdx = static_cast<int>(i);
            noteLocalProgress = (currBeat - cursor) / dur;
            noteDur = dur;
            break;
        }
        cursor += dur;
    }

    if (matchedIdx != activeNoteStepIndex)
    {
        const bool prevWasGlide = (activeNoteStepIndex >= 0 &&
                                   activeNoteStepIndex < static_cast<int>(ex.notes.size()) &&
                                   ex.notes[static_cast<size_t>(activeNoteStepIndex)].isGlide);

        if (matchedIdx >= 0)
        {
            const auto& step = ex.notes[static_cast<size_t>(matchedIdx)];
            if (step.isRest())
            {
                if (activeNoteMidi >= 0)
                {
                    synth.noteOff(activeNoteMidi);
                    activeNoteMidi = -1;
                }
            }
            else
            {
                const int targetMidi = std::clamp(root + step.semitoneOffset, 24, 108);
                if (prevWasGlide && step.isGlide && activeNoteMidi >= 0)
                {
                    const double glideSec = (noteDur * 60.0 / ce.bpm) * 0.85;
                    synth.glideActiveTo(targetMidi, glideSec);
                    activeNoteMidi = targetMidi;
                }
                else
                {
                    if (activeNoteMidi >= 0)
                        synth.noteOff(activeNoteMidi);
                    synth.noteOn(targetMidi, 0.78f, false);
                    activeNoteMidi = targetMidi;
                }
            }
            activeNoteReleasedEarly = false;
        }
        else
        {
            if (activeNoteMidi >= 0)
            {
                synth.noteOff(activeNoteMidi);
                activeNoteMidi = -1;
            }
        }

        activeNoteStepIndex = matchedIdx;
    }
    else if (matchedIdx >= 0)
    {
        // Release staccato notes at 45% of their beat length
        const auto& step = ex.notes[static_cast<size_t>(matchedIdx)];
        if (step.isStaccato && !activeNoteReleasedEarly && noteLocalProgress >= 0.45 && activeNoteMidi >= 0)
        {
            synth.noteOff(activeNoteMidi);
            activeNoteMidi = -1;
            activeNoteReleasedEarly = true;
        }
    }

    // 3. Closing / Last-Note Cadence Chord (plays immediately after the sequence ends,
    //    forming a two-chord transition together with the next key's opening chord)
    if (ex.playChordCue && ex.restBetweenKeysBeats >= 0.5)
    {
        const double closeStart = patternEnd + std::min(0.06, ex.restBetweenKeysBeats * 0.08);
        const double closeRelease = patternEnd + ex.restBetweenKeysBeats * 0.86;
        if (activeChordPhase != 2 && currBeat >= closeStart && currBeat < closeRelease && prevBeat <= closeStart + 0.12)
        {
            if (activeNoteMidi >= 0)
            {
                synth.noteOff(activeNoteMidi);
                activeNoteMidi = -1;
            }
            const int lastOff = findLastNoteOffset();
            playTriad(root + lastOff, 0.43f);
            activeChordPhase = 2;
        }
        else if (activeChordPhase == 2 && currBeat >= closeRelease)
        {
            releaseChord();
        }
    }
}

double ExerciseScheduler::computeTotalEstimatedSecondsLocked() const
{
    double total = 0.0;
    for (const auto& ce : queue)
    {
        const double beats = static_cast<double>(ce.rootSequence.size()) * ce.totalBeatsPerKey;
        total += (beats / std::max(30.0, ce.bpm)) * 60.0;
    }
    return total;
}

void ExerciseScheduler::appendKeyVisualsLocked(const CompiledExercise& ce,
                                               int kIdx,
                                               double keyStartRelSec,
                                               double pastSec,
                                               double futureSec,
                                               std::vector<TargetNoteVisual>& out) const
{
    if (kIdx < 0 || kIdx >= static_cast<int>(ce.rootSequence.size()))
        return;

    const auto& ex = ce.exercise;
    const int root = ce.rootSequence[static_cast<size_t>(kIdx)];
    const double secPerBeat = 60.0 / std::max(30.0, ce.bpm);

    double cursorBeats = 0.0;
    if (ex.playChordCue && ex.chordCueBeats > 0.0)
    {
        const double s0 = keyStartRelSec;
        const double s1 = keyStartRelSec + (ex.chordCueBeats * 0.88) * secPerBeat;
        if (s1 >= -pastSec && s0 <= futureSec)
        {
            TargetNoteVisual v;
            v.startRelSec = s0;
            v.endRelSec = s1;
            v.startMidi = static_cast<double>(root);
            v.endMidi = static_cast<double>(root);
            v.isChordCue = true;
            v.keyRootMidi = root;
            out.push_back(v);
        }
        cursorBeats += ex.chordCueBeats;
    }

    int lastNoteOffset = 0;
    for (size_t i = 0; i < ex.notes.size(); ++i)
    {
        const auto& step = ex.notes[i];
        const double dur = std::max(0.05, step.durationBeats);
        const double s0 = keyStartRelSec + cursorBeats * secPerBeat;
        const double s1 = s0 + (step.isStaccato ? dur * 0.55 : dur * 0.94) * secPerBeat;

        if (!step.isRest())
        {
            lastNoteOffset = step.semitoneOffset;
            if (s1 >= -pastSec && s0 <= futureSec)
            {
                TargetNoteVisual v;
                v.startRelSec = s0;
                v.endRelSec = s1;
                v.endMidi = static_cast<double>(root + step.semitoneOffset);
                if (step.isGlide && i > 0 && !ex.notes[i - 1].isRest())
                    v.startMidi = static_cast<double>(root + ex.notes[i - 1].semitoneOffset);
                else
                    v.startMidi = v.endMidi;

                v.isChordCue = false;
                v.isGlide = step.isGlide;
                v.isStaccato = step.isStaccato;
                v.keyRootMidi = root;
                out.push_back(v);
            }
        }

        cursorBeats += dur;
    }

    // Visual pill for the closing / last-note cadence chord before the next key's opening chord
    if (ex.playChordCue && ex.restBetweenKeysBeats >= 0.5)
    {
        const double closeStartSec = keyStartRelSec + (cursorBeats + 0.06) * secPerBeat;
        const double closeEndSec = keyStartRelSec + (cursorBeats + ex.restBetweenKeysBeats * 0.88) * secPerBeat;
        if (closeEndSec >= -pastSec && closeStartSec <= futureSec)
        {
            const int closingRoot = std::clamp(root + lastNoteOffset, 36, 84);
            TargetNoteVisual v;
            v.startRelSec = closeStartSec;
            v.endRelSec = closeEndSec;
            v.startMidi = static_cast<double>(closingRoot);
            v.endMidi = static_cast<double>(closingRoot);
            v.isChordCue = true;
            v.keyRootMidi = closingRoot;
            out.push_back(v);
        }
    }
}

SchedulerSnapshot ExerciseScheduler::getSnapshot(double pastSec, double futureSec) const
{
    const juce::SpinLock::ScopedLockType sl(lock);

    SchedulerSnapshot snap;
    snap.mode = mode;
    snap.playing = playing;
    snap.completed = completed;
    snap.routineName = routineName;
    snap.elapsedSeconds = elapsedSeconds;
    snap.totalEstimatedSeconds = computeTotalEstimatedSecondsLocked();

    if (queue.empty())
        return snap;

    const auto& ce = queue[static_cast<size_t>(exerciseIndex)];
    snap.exerciseName = ce.exercise.name;
    snap.syllableCue = ce.exercise.syllableCue;
    snap.techniqueTip = ce.exercise.techniqueTip;
    snap.exerciseIndex = exerciseIndex;
    snap.totalExercises = static_cast<int>(queue.size());
    snap.keyIndex = keyIndex;
    snap.totalKeys = static_cast<int>(ce.rootSequence.size());
    snap.currentBpm = ce.bpm;

    if (!ce.rootSequence.empty())
    {
        snap.currentRootMidi = ce.rootSequence[static_cast<size_t>(
            std::clamp(keyIndex, 0, static_cast<int>(ce.rootSequence.size()) - 1))];
    }

    // Build scrolling target note visuals covering [-pastSec, +futureSec] around playhead (t = 0)
    const double secPerBeat = 60.0 / std::max(30.0, ce.bpm);
    const double keyDurSec = std::max(0.25, ce.totalBeatsPerKey * secPerBeat);
    const double currKeyStartRelSec = -beatInKey * secPerBeat;

    const int minOffset = std::max(-32, -static_cast<int>(std::ceil(std::max(0.0, pastSec) / keyDurSec)) - 2);
    const int maxOffset = std::min(32, static_cast<int>(std::ceil(std::max(0.0, futureSec) / keyDurSec)) + 2);

    for (int offset = minOffset; offset <= maxOffset; ++offset)
    {
        const int kIdx = keyIndex + offset;
        const double kStart = currKeyStartRelSec + static_cast<double>(offset) * keyDurSec;
        appendKeyVisualsLocked(ce, kIdx, kStart, pastSec, futureSec, snap.visibleTargets);
    }

    // Determine exact active target pitch at t = 0
    for (const auto& tv : snap.visibleTargets)
    {
        if (tv.startRelSec <= 0.0 && tv.endRelSec >= 0.0)
        {
            if (tv.isChordCue)
            {
                snap.inChordCue = true;
            }
            else
            {
                const double span = std::max(0.001, tv.endRelSec - tv.startRelSec);
                const double alpha = std::clamp((0.0 - tv.startRelSec) / span, 0.0, 1.0);
                snap.activeTargetMidi = tv.startMidi + (tv.endMidi - tv.startMidi) * alpha;
                snap.hasActiveTarget = true;
                break;
            }
        }
    }

    return snap;
}

} // namespace vt
