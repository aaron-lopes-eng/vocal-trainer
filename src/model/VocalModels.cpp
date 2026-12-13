#include "VocalModels.h"
#include <algorithm>
#include <array>

namespace vt
{

juce::String midiToNoteName(int midiNote)
{
    static constexpr std::array<const char*, 12> names = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int clamped = std::clamp(midiNote, 0, 127);
    const int pc = clamped % 12;
    const int octave = (clamped / 12) - 1;
    return juce::String(names[static_cast<size_t>(pc)]) + juce::String(octave);
}

int noteNameToMidi(const juce::String& name, int fallback)
{
    auto trimmed = name.trim().toUpperCase();
    if (trimmed.isEmpty())
        return fallback;

    int pc = -1;
    switch (trimmed[0])
    {
        case 'C': pc = 0; break;
        case 'D': pc = 2; break;
        case 'E': pc = 4; break;
        case 'F': pc = 5; break;
        case 'G': pc = 7; break;
        case 'A': pc = 9; break;
        case 'B': pc = 11; break;
        default: return fallback;
    }

    int idx = 1;
    if (idx < trimmed.length())
    {
        if (trimmed[idx] == '#') { pc += 1; idx++; }
        else if (trimmed[idx] == 'B') { pc -= 1; idx++; }
    }

    auto octaveStr = trimmed.substring(idx);
    if (octaveStr.isEmpty())
        return fallback;

    const int octave = octaveStr.getIntValue();
    return std::clamp((octave + 1) * 12 + pc, 0, 127);
}

juce::String formatDuration(double totalSeconds)
{
    const int secs = std::max(0, static_cast<int>(std::round(totalSeconds)));
    const int mins = secs / 60;
    const int rem = secs % 60;
    if (mins == 0)
        return juce::String(rem) + "s";
    return juce::String(mins) + "m " + juce::String(rem).paddedLeft('0', 2) + "s";
}

int Exercise::minSemitoneOffset() const noexcept
{
    int minOff = 0;
    bool found = false;
    for (const auto& n : notes)
    {
        if (n.isRest()) continue;
        if (!found || n.semitoneOffset < minOff)
        {
            minOff = n.semitoneOffset;
            found = true;
        }
    }
    return minOff;
}

int Exercise::maxSemitoneOffset() const noexcept
{
    int maxOff = 0;
    bool found = false;
    for (const auto& n : notes)
    {
        if (n.isRest()) continue;
        if (!found || n.semitoneOffset > maxOff)
        {
            maxOff = n.semitoneOffset;
            found = true;
        }
    }
    return maxOff;
}

double Exercise::patternBeats() const noexcept
{
    double sum = 0.0;
    for (const auto& n : notes)
        sum += std::max(0.05, n.durationBeats);
    return sum;
}

double Exercise::totalBeatsPerKey() const noexcept
{
    return (playChordCue ? chordCueBeats : 0.0) + patternBeats() + restBetweenKeysBeats;
}

std::vector<VoiceTypePreset> getVoiceTypePresets()
{
    return {
        { "Bass",             40, 64, 55, 60 }, // E2 - E4, G3 / C4
        { "Baritone",         43, 67, 58, 63 }, // G2 - G4, A#3 / D#4
        { "Baritone / Tenor", 45, 69, 59, 64 }, // A2 - A4, B3 / E4
        { "Tenor",            48, 72, 62, 67 }, // C3 - C5, D4 / G4
        { "Alto / Mezzo",     53, 77, 64, 73 }, // F3 - F5, E4 / C#5
        { "Soprano",          60, 84, 66, 78 }  // C4 - C6, F#4 / F#5
    };
}

std::vector<int> computeExerciseRootSequence(const Exercise& ex,
                                             const UserProfile& profile,
                                             int trimLowOverride,
                                             int trimHighOverride)
{
    const int trimLow = (trimLowOverride >= 0) ? trimLowOverride : ex.rangeTrimLow;
    const int trimHigh = (trimHighOverride >= 0) ? trimHighOverride : ex.rangeTrimHigh;

    const int userLow = std::min(profile.lowMidiNote, profile.highMidiNote);
    const int userHigh = std::max(profile.lowMidiNote, profile.highMidiNote);

    const int minOff = ex.minSemitoneOffset();
    const int maxOff = ex.maxSemitoneOffset();

    int startRoot = userLow + trimLow - minOff;
    int endRoot = userHigh - trimHigh - maxOff;

    // Ensure at least a small usable span even if user's range is tight for wide arpeggios
    if (endRoot < startRoot)
    {
        startRoot = std::clamp(userLow - minOff, 24, 96);
        endRoot = std::clamp(std::max(startRoot, userHigh - maxOff), startRoot, 96);
    }

    const int step = std::max(1, ex.stepSemitones);
    std::vector<int> roots;

    if (ex.progression == ProgressionMode::SingleKey)
    {
        roots.push_back(std::clamp((startRoot + endRoot) / 2, 24, 96));
        return roots;
    }

    if (ex.progression == ProgressionMode::AscendingOnly)
    {
        for (int r = startRoot; r <= endRoot; r += step)
            roots.push_back(r);
    }
    else if (ex.progression == ProgressionMode::DescendingOnly)
    {
        for (int r = endRoot; r >= startRoot; r -= step)
            roots.push_back(r);
    }
    else // UpThenDown
    {
        for (int r = startRoot; r <= endRoot; r += step)
            roots.push_back(r);
        for (int r = endRoot - step; r >= startRoot; r -= step)
            roots.push_back(r);
    }

    if (roots.empty())
        roots.push_back(std::clamp(startRoot, 24, 96));

    return roots;
}

double estimateExerciseDurationSeconds(const Exercise& ex,
                                       const UserProfile& profile,
                                       double bpmOverride,
                                       int trimLowOverride,
                                       int trimHighOverride)
{
    const double bpm = std::clamp((bpmOverride > 0.0) ? bpmOverride : ex.defaultBpm, 30.0, 260.0);
    const auto roots = computeExerciseRootSequence(ex, profile, trimLowOverride, trimHighOverride);
    const double totalBeats = static_cast<double>(roots.size()) * ex.totalBeatsPerKey();
    return (totalBeats / bpm) * 60.0;
}

double estimateRoutineDurationSeconds(const Routine& routine,
                                      const std::vector<Exercise>& exercises,
                                      const UserProfile& profile)
{
    double total = 0.0;
    for (const auto& step : routine.steps)
    {
        auto it = std::find_if(exercises.begin(), exercises.end(),
                               [&](const Exercise& e) { return e.id == step.exerciseId; });
        if (it != exercises.end())
        {
            total += estimateExerciseDurationSeconds(*it, profile,
                                                     step.bpmOverride,
                                                     step.rangeTrimLowOverride,
                                                     step.rangeTrimHighOverride);
        }
    }
    return total;
}

juce::var noteStepToVar(const NoteStep& s)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("semitoneOffset", s.semitoneOffset);
    obj->setProperty("durationBeats", s.durationBeats);
    obj->setProperty("isGlide", s.isGlide);
    obj->setProperty("isStaccato", s.isStaccato);
    return juce::var(obj);
}

NoteStep noteStepFromVar(const juce::var& v)
{
    NoteStep s;
    if (auto* obj = v.getDynamicObject())
    {
        s.semitoneOffset = static_cast<int>(obj->getProperty("semitoneOffset"));
        s.durationBeats = static_cast<double>(obj->getProperty("durationBeats"));
        if (s.durationBeats <= 0.0) s.durationBeats = 0.5;
        s.isGlide = static_cast<bool>(obj->getProperty("isGlide"));
        s.isStaccato = static_cast<bool>(obj->getProperty("isStaccato"));
    }
    return s;
}

juce::var exerciseToVar(const Exercise& ex)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", ex.id);
    obj->setProperty("name", ex.name);
    obj->setProperty("syllableCue", ex.syllableCue);
    obj->setProperty("techniqueTip", ex.techniqueTip);
    obj->setProperty("defaultBpm", ex.defaultBpm);
    obj->setProperty("playChordCue", ex.playChordCue);
    obj->setProperty("chordCueBeats", ex.chordCueBeats);
    obj->setProperty("restBetweenKeysBeats", ex.restBetweenKeysBeats);
    obj->setProperty("progression", static_cast<int>(ex.progression));
    obj->setProperty("rangeTrimLow", ex.rangeTrimLow);
    obj->setProperty("rangeTrimHigh", ex.rangeTrimHigh);
    obj->setProperty("stepSemitones", ex.stepSemitones);
    obj->setProperty("isBuiltIn", ex.isBuiltIn);

    juce::Array<juce::var> notesArr;
    for (const auto& n : ex.notes)
        notesArr.add(noteStepToVar(n));
    obj->setProperty("notes", notesArr);

    return juce::var(obj);
}

Exercise exerciseFromVar(const juce::var& v)
{
    Exercise ex;
    if (auto* obj = v.getDynamicObject())
    {
        ex.id = obj->getProperty("id").toString();
        ex.name = obj->getProperty("name").toString();
        ex.syllableCue = obj->getProperty("syllableCue").toString();
        ex.techniqueTip = obj->getProperty("techniqueTip").toString();
        ex.defaultBpm = static_cast<double>(obj->getProperty("defaultBpm"));
        if (ex.defaultBpm < 30.0) ex.defaultBpm = 100.0;
        ex.playChordCue = obj->hasProperty("playChordCue") ? static_cast<bool>(obj->getProperty("playChordCue")) : true;
        ex.chordCueBeats = obj->hasProperty("chordCueBeats") ? static_cast<double>(obj->getProperty("chordCueBeats")) : 1.0;
        ex.restBetweenKeysBeats = obj->hasProperty("restBetweenKeysBeats") ? static_cast<double>(obj->getProperty("restBetweenKeysBeats")) : 1.0;
        ex.progression = static_cast<ProgressionMode>(static_cast<int>(obj->getProperty("progression")));
        ex.rangeTrimLow = static_cast<int>(obj->getProperty("rangeTrimLow"));
        ex.rangeTrimHigh = static_cast<int>(obj->getProperty("rangeTrimHigh"));
        ex.stepSemitones = std::max(1, static_cast<int>(obj->getProperty("stepSemitones")));
        ex.isBuiltIn = static_cast<bool>(obj->getProperty("isBuiltIn"));

        if (auto* arr = obj->getProperty("notes").getArray())
        {
            for (const auto& item : *arr)
                ex.notes.push_back(noteStepFromVar(item));
        }
    }
    return ex;
}

juce::var routineToVar(const Routine& r)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", r.id);
    obj->setProperty("name", r.name);
    obj->setProperty("description", r.description);
    obj->setProperty("isBuiltIn", r.isBuiltIn);

    juce::Array<juce::var> stepsArr;
    for (const auto& s : r.steps)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty("exerciseId", s.exerciseId);
        so->setProperty("bpmOverride", s.bpmOverride);
        so->setProperty("rangeTrimLowOverride", s.rangeTrimLowOverride);
        so->setProperty("rangeTrimHighOverride", s.rangeTrimHighOverride);
        stepsArr.add(juce::var(so));
    }
    obj->setProperty("steps", stepsArr);
    return juce::var(obj);
}

Routine routineFromVar(const juce::var& v)
{
    Routine r;
    if (auto* obj = v.getDynamicObject())
    {
        r.id = obj->getProperty("id").toString();
        r.name = obj->getProperty("name").toString();
        r.description = obj->getProperty("description").toString();
        r.isBuiltIn = static_cast<bool>(obj->getProperty("isBuiltIn"));

        if (auto* arr = obj->getProperty("steps").getArray())
        {
            for (const auto& item : *arr)
            {
                if (auto* so = item.getDynamicObject())
                {
                    RoutineStep s;
                    s.exerciseId = so->getProperty("exerciseId").toString();
                    s.bpmOverride = static_cast<double>(so->getProperty("bpmOverride"));
                    s.rangeTrimLowOverride = so->hasProperty("rangeTrimLowOverride")
                                                 ? static_cast<int>(so->getProperty("rangeTrimLowOverride"))
                                                 : -1;
                    s.rangeTrimHighOverride = so->hasProperty("rangeTrimHighOverride")
                                                  ? static_cast<int>(so->getProperty("rangeTrimHighOverride"))
                                                  : -1;
                    r.steps.push_back(std::move(s));
                }
            }
        }
    }
    return r;
}

juce::var profileToVar(const UserProfile& p)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("voiceTypeName", p.voiceTypeName);
    obj->setProperty("lowMidiNote", p.lowMidiNote);
    obj->setProperty("highMidiNote", p.highMidiNote);
    obj->setProperty("passaggio1Midi", p.passaggio1Midi);
    obj->setProperty("passaggio2Midi", p.passaggio2Midi);
    obj->setProperty("noiseGateDb", p.noiseGateDb);
    obj->setProperty("inputGainDb", p.inputGainDb);
    obj->setProperty("guideVolume", p.guideVolume);
    obj->setProperty("backingVolume", p.backingVolume);
    obj->setProperty("monitorDry", p.monitorDry);
    obj->setProperty("inputChannelMode", static_cast<int>(p.inputChannelMode));
    obj->setProperty("language", Localization::languageToCode(p.language));
    obj->setProperty("lastSelectedRoutineId", p.lastSelectedRoutineId);
    obj->setProperty("lessonNotes", p.lessonNotes);
    return juce::var(obj);
}

UserProfile profileFromVar(const juce::var& v)
{
    UserProfile p;
    if (auto* obj = v.getDynamicObject())
    {
        if (obj->hasProperty("voiceTypeName")) p.voiceTypeName = obj->getProperty("voiceTypeName").toString();
        if (obj->hasProperty("lowMidiNote")) p.lowMidiNote = static_cast<int>(obj->getProperty("lowMidiNote"));
        if (obj->hasProperty("highMidiNote")) p.highMidiNote = static_cast<int>(obj->getProperty("highMidiNote"));
        if (obj->hasProperty("passaggio1Midi")) p.passaggio1Midi = static_cast<int>(obj->getProperty("passaggio1Midi"));
        if (obj->hasProperty("passaggio2Midi")) p.passaggio2Midi = static_cast<int>(obj->getProperty("passaggio2Midi"));
        if (obj->hasProperty("noiseGateDb")) p.noiseGateDb = static_cast<float>(obj->getProperty("noiseGateDb"));
        if (obj->hasProperty("inputGainDb")) p.inputGainDb = static_cast<float>(obj->getProperty("inputGainDb"));
        if (obj->hasProperty("guideVolume")) p.guideVolume = static_cast<float>(obj->getProperty("guideVolume"));
        if (obj->hasProperty("backingVolume")) p.backingVolume = static_cast<float>(obj->getProperty("backingVolume"));
        if (obj->hasProperty("monitorDry")) p.monitorDry = static_cast<bool>(obj->getProperty("monitorDry"));
        if (obj->hasProperty("inputChannelMode"))
            p.inputChannelMode = static_cast<InputChannelMode>(static_cast<int>(obj->getProperty("inputChannelMode")));
        if (obj->hasProperty("language"))
            p.language = Localization::languageFromCode(obj->getProperty("language").toString());
        if (obj->hasProperty("lastSelectedRoutineId"))
            p.lastSelectedRoutineId = obj->getProperty("lastSelectedRoutineId").toString();
        if (obj->hasProperty("lessonNotes"))
            p.lessonNotes = obj->getProperty("lessonNotes").toString();
    }
    return p;
}

juce::var songItemToVar(const SongItem& s)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", s.id);
    obj->setProperty("title", s.title);
    obj->setProperty("filePath", s.filePath);
    obj->setProperty("sourceUrl", s.sourceUrl);
    obj->setProperty("notes", s.notes);
    obj->setProperty("preferredTranspose", s.preferredTranspose);
    obj->setProperty("preferredSpeed", s.preferredSpeed);
    obj->setProperty("scaleRootPitchClass", s.scaleRootPitchClass);
    obj->setProperty("scaleIsMinor", s.scaleIsMinor);
    return juce::var(obj);
}

SongItem songItemFromVar(const juce::var& v)
{
    SongItem s;
    if (auto* obj = v.getDynamicObject())
    {
        s.id = obj->getProperty("id").toString();
        s.title = obj->getProperty("title").toString();
        s.filePath = obj->getProperty("filePath").toString();
        s.sourceUrl = obj->getProperty("sourceUrl").toString();
        s.notes = obj->getProperty("notes").toString();
        s.preferredTranspose = static_cast<float>(obj->getProperty("preferredTranspose"));
        s.preferredSpeed = obj->hasProperty("preferredSpeed") ? static_cast<double>(obj->getProperty("preferredSpeed")) : 1.0;
        if (s.preferredSpeed < 0.5) s.preferredSpeed = 1.0;
        s.scaleRootPitchClass = obj->hasProperty("scaleRootPitchClass") ? static_cast<int>(obj->getProperty("scaleRootPitchClass")) : -1;
        s.scaleIsMinor = static_cast<bool>(obj->getProperty("scaleIsMinor"));
    }
    return s;
}

juce::var takeItemToVar(const TakeItem& t)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", t.id);
    obj->setProperty("name", t.name);
    obj->setProperty("contextLabel", t.contextLabel);
    obj->setProperty("wavFilePath", t.wavFilePath);
    obj->setProperty("durationSeconds", t.durationSeconds);
    obj->setProperty("inTunePercent", t.inTunePercent);
    obj->setProperty("avgBiasCents", t.avgBiasCents);
    obj->setProperty("createdIso", t.createdIso);
    obj->setProperty("backingFilePath", t.backingFilePath);
    obj->setProperty("backingStartSeconds", t.backingStartSeconds);
    obj->setProperty("backingTranspose", t.backingTranspose);
    obj->setProperty("backingSpeed", t.backingSpeed);
    return juce::var(obj);
}

TakeItem takeItemFromVar(const juce::var& v)
{
    TakeItem t;
    if (auto* obj = v.getDynamicObject())
    {
        t.id = obj->getProperty("id").toString();
        t.name = obj->getProperty("name").toString();
        t.contextLabel = obj->getProperty("contextLabel").toString();
        t.wavFilePath = obj->getProperty("wavFilePath").toString();
        t.durationSeconds = static_cast<double>(obj->getProperty("durationSeconds"));
        t.inTunePercent = static_cast<double>(obj->getProperty("inTunePercent"));
        t.avgBiasCents = static_cast<double>(obj->getProperty("avgBiasCents"));
        t.createdIso = obj->getProperty("createdIso").toString();
        if (obj->hasProperty("backingFilePath")) t.backingFilePath = obj->getProperty("backingFilePath").toString();
        if (obj->hasProperty("backingStartSeconds")) t.backingStartSeconds = static_cast<double>(obj->getProperty("backingStartSeconds"));
        if (obj->hasProperty("backingTranspose")) t.backingTranspose = static_cast<float>(obj->getProperty("backingTranspose"));
        if (obj->hasProperty("backingSpeed"))
        {
            t.backingSpeed = static_cast<double>(obj->getProperty("backingSpeed"));
            if (t.backingSpeed < 0.5) t.backingSpeed = 1.0;
        }
    }
    return t;
}

} // namespace vt
