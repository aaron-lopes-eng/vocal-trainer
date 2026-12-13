#include "PresetLibrary.h"
#include <algorithm>

namespace vt
{

namespace
{
std::vector<NoteStep> makePattern(std::initializer_list<int> offsets,
                                  double noteBeats = 0.5,
                                  double lastNoteBeats = 1.0,
                                  bool glide = false,
                                  bool staccato = false)
{
    std::vector<NoteStep> out;
    out.reserve(offsets.size());
    size_t idx = 0;
    const size_t n = offsets.size();
    for (int off : offsets)
    {
        NoteStep s;
        s.semitoneOffset = off;
        s.durationBeats = (idx + 1 == n) ? lastNoteBeats : noteBeats;
        s.isGlide = glide;
        s.isStaccato = staccato && (idx + 1 != n);
        out.push_back(s);
        ++idx;
    }
    return out;
}
} // namespace

PresetLibrary::PresetLibrary()
{
    populateBuiltInDefaults();
}

juce::File PresetLibrary::getDefaultStorageFile()
{
    auto appData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    return appData.getChildFile("VocalTrainer").getChildFile("library.json");
}

void PresetLibrary::populateBuiltInDefaults()
{
    exercises.clear();
    routines.clear();
    profile = UserProfile{};

    // 1. Gentle Hum (5-tone)
    {
        Exercise ex;
        ex.id = "ex_hum_5tone";
        ex.name = "Gentle Hum (5-Tone)";
        ex.syllableCue = "Hum (Mmm)";
        ex.techniqueTip = "Keep lips lightly closed, jaw relaxed, feel gentle buzz in the mask.";
        ex.notes = makePattern({ 0, 2, 4, 5, 7, 5, 4, 2, 0 }, 0.5, 1.0);
        ex.defaultBpm = 104.0;
        ex.rangeTrimLow = 2;
        ex.rangeTrimHigh = 6;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 2. Hum -> Open Vowel (Mmm-Ah)
    {
        Exercise ex;
        ex.id = "ex_hum_to_ah";
        ex.name = "Hum to Vowel (Mmm-Ah)";
        ex.syllableCue = "Mmm -> Ah";
        ex.techniqueTip = "Start on a resonant hum, then drop your jaw smoothly into an open 'Ah'.";
        ex.notes = makePattern({ 0, 2, 4, 5, 7, 5, 4, 2, 0 }, 0.5, 1.0);
        ex.defaultBpm = 98.0;
        ex.rangeTrimLow = 2;
        ex.rangeTrimHigh = 5;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 3. Lip Trill (5-Tone)
    {
        Exercise ex;
        ex.id = "ex_lip_trill_5tone";
        ex.name = "Lip Trill (5-Tone)";
        ex.syllableCue = "Lip Trill (Brr)";
        ex.techniqueTip = "Steady, balanced airflow—keep cheeks soft and avoid pushing volume.";
        ex.notes = makePattern({ 0, 2, 4, 5, 7, 5, 4, 2, 0 }, 0.5, 1.0);
        ex.defaultBpm = 110.0;
        ex.rangeTrimLow = 1;
        ex.rangeTrimHigh = 3;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 4. Lip Trill (Octave Arpeggio)
    {
        Exercise ex;
        ex.id = "ex_lip_trill_octave";
        ex.name = "Lip Trill (Octave Arpeggio)";
        ex.syllableCue = "Lip Trill (Brr)";
        ex.techniqueTip = "Glide smoothly across your bridge without adding throat squeeze.";
        ex.notes = makePattern({ 0, 4, 7, 12, 7, 4, 0 }, 0.5, 1.0);
        ex.defaultBpm = 102.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 0;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 5. Descending "Yah"
    {
        Exercise ex;
        ex.id = "ex_yah_desc";
        ex.name = "Descending 'Yah' Scale";
        ex.syllableCue = "Yah";
        ex.techniqueTip = "Start light on the top note, release jaw tension as you descend.";
        ex.notes = makePattern({ 7, 5, 4, 2, 0 }, 0.5, 1.0);
        ex.defaultBpm = 94.0;
        ex.rangeTrimLow = 1;
        ex.rangeTrimHigh = 2;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 6. "Mum" Resonance (Octave Arpeggio)
    {
        Exercise ex;
        ex.id = "ex_mum_octave";
        ex.name = "'Mum' Resonance (Octave)";
        ex.syllableCue = "Mum";
        ex.techniqueTip = "Keep the 'M' forward on the lips, drop jaw loosely into a relaxed 'uh'.";
        ex.notes = makePattern({ 0, 4, 7, 12, 7, 4, 0 }, 0.5, 1.0);
        ex.defaultBpm = 98.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 1;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 7. "Goog" Extended Arpeggio (Bridge Builder)
    {
        Exercise ex;
        ex.id = "ex_goog_bridge";
        ex.name = "'Goog' Bridge Arpeggio";
        ex.syllableCue = "Goog";
        ex.techniqueTip = "Firm, clean 'G' onset; lift soft palate and let chest blend into mix.";
        ex.notes = makePattern({ 0, 4, 7, 12, 16, 12, 7, 4, 0 }, 0.5, 1.0);
        ex.defaultBpm = 98.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 0;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 8. Open Vowel "Ah / Eh" (5-Tone)
    {
        Exercise ex;
        ex.id = "ex_ah_open_5tone";
        ex.name = "Open Vowel 'Ah / Eh' (5-Tone)";
        ex.syllableCue = "Ah / Eh";
        ex.techniqueTip = "Tall, open vocal tract—keep intonation centered without spreading wide.";
        ex.notes = makePattern({ 0, 2, 4, 5, 7, 5, 4, 2, 0 }, 0.5, 1.0);
        ex.defaultBpm = 102.0;
        ex.rangeTrimLow = 1;
        ex.rangeTrimHigh = 2;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 9. "Gee / Nay" Agility Run
    {
        Exercise ex;
        ex.id = "ex_gee_nay_agility";
        ex.name = "'Gee / Nay' Agility Scale";
        ex.syllableCue = "Gee / Nay";
        ex.techniqueTip = "Crisp vocal fold closure; stay light and articulate every pitch cleanly.";
        ex.notes = makePattern({ 0, 2, 4, 5, 7, 5, 4, 2, 4, 5, 7, 5, 4, 2, 0 }, 0.375, 1.0);
        ex.defaultBpm = 118.0;
        ex.rangeTrimLow = 2;
        ex.rangeTrimHigh = 2;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 10. Octave Siren / Glide
    {
        Exercise ex;
        ex.id = "ex_octave_siren";
        ex.name = "Octave Siren (Glide)";
        ex.syllableCue = "Ooh / Ng (Slide)";
        ex.techniqueTip = "Slide continuously between root and octave—iron out any register flip.";
        ex.notes = {
            { 0,  1.0, true, false },
            { 12, 2.0, true, false },
            { 0,  2.0, true, false }
        };
        ex.defaultBpm = 94.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 0;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 11. Staccato "Ha" Precision Arpeggio
    {
        Exercise ex;
        ex.id = "ex_staccato_ha";
        ex.name = "Staccato 'Ha' Precision";
        ex.syllableCue = "Ha - Ha - Ha";
        ex.techniqueTip = "Bounce from the diaphragm with clean, instant pitch accuracy on each note.";
        ex.notes = makePattern({ 0, 4, 7, 12, 7, 4, 0 }, 0.5, 1.0, false, true);
        ex.defaultBpm = 104.0;
        ex.rangeTrimLow = 1;
        ex.rangeTrimHigh = 1;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 12. Open Vowel Sustain (Stability & Vibrato)
    {
        Exercise ex;
        ex.id = "ex_vowel_sustain";
        ex.name = "Open Vowel Sustain (5th Hold)";
        ex.syllableCue = "Ah (Hold 5th)";
        ex.techniqueTip = "Lock pitch steady in the green zone on the held 5th; let natural vibrato bloom.";
        ex.notes = {
            { 0, 0.5, false, false },
            { 2, 0.5, false, false },
            { 4, 0.5, false, false },
            { 5, 0.5, false, false },
            { 7, 2.5, false, false },
            { 5, 0.5, false, false },
            { 4, 0.5, false, false },
            { 2, 0.5, false, false },
            { 0, 1.5, false, false }
        };
        ex.defaultBpm = 96.0;
        ex.rangeTrimLow = 2;
        ex.rangeTrimHigh = 3;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 13. Utility: Sustained Pitch Hold
    {
        Exercise ex;
        ex.id = "ex_pitch_hold";
        ex.name = "Sustained Pitch Hold (Intonation)";
        ex.syllableCue = "Ooh / Ah";
        ex.techniqueTip = "Attack cleanly without scooping and hold dead-center for 4 full beats.";
        ex.notes = { { 0, 4.0, false, false } };
        ex.defaultBpm = 80.0;
        ex.rangeTrimLow = 2;
        ex.rangeTrimHigh = 4;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // 14. Utility: Interval Jumps (3rds, 5ths, Octaves)
    {
        Exercise ex;
        ex.id = "ex_intervals";
        ex.name = "Interval Accuracy (3rd - 5th - 8th)";
        ex.syllableCue = "La / Nee";
        ex.techniqueTip = "Hear each target note mentally before jumping—avoid sliding into the top note.";
        ex.notes = makePattern({ 0, 4, 0, 7, 0, 12, 7, 4, 0 }, 0.75, 1.25);
        ex.defaultBpm = 96.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 1;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // ------------------------------------------------------------------
    // Four Jacobs-style duration-tiered warm-up routines (5 / 10 / 15 / 20m)
    // ------------------------------------------------------------------

    // 5-Minute Quick Warm-Up
    {
        Routine r;
        r.id = "routine_5min";
        r.name = "5 Min — Quick Warm-Up";
        r.description = "Fast progressive wake-up: Hum, Lip Trill, Mum resonance, and open vowel agility.";
        r.isBuiltIn = true;
        r.steps = {
            { "ex_hum_5tone",        112.0, 3, 6 },
            { "ex_lip_trill_5tone",  118.0, 2, 4 },
            { "ex_mum_octave",       108.0, 1, 2 },
            { "ex_ah_open_5tone",    114.0, 2, 4 }
        };
        routines.push_back(std::move(r));
    }

    // 10-Minute Daily Warm-Up (Default — inspired by Jacobs Vocal Academy 10-Min Warm Up)
    {
        Routine r;
        r.id = "routine_10min";
        r.name = "10 Min — Daily Warm-Up";
        r.description = "Balanced daily warm-up (default): Hum, Lip Trills, Mum bridge work, open vowels, and agility.";
        r.isBuiltIn = true;
        r.steps = {
            { "ex_hum_5tone",        104.0, 2, 6 },
            { "ex_lip_trill_5tone",  110.0, 1, 3 },
            { "ex_lip_trill_octave", 102.0, 0, 0 },
            { "ex_mum_octave",        98.0, 0, 1 },
            { "ex_ah_open_5tone",    102.0, 1, 2 },
            { "ex_gee_nay_agility",  118.0, 2, 2 }
        };
        routines.push_back(std::move(r));
    }

    // 15-Minute Full Warm-Up
    {
        Routine r;
        r.id = "routine_15min";
        r.name = "15 Min — Full Warm-Up";
        r.description = "Comprehensive warm-up adding Hum-to-Vowel, descending 'Yah', and 'Goog' bridge arpeggios.";
        r.isBuiltIn = true;
        r.steps = {
            { "ex_hum_5tone",        104.0, 2, 6 },
            { "ex_hum_to_ah",         98.0, 2, 5 },
            { "ex_lip_trill_5tone",  110.0, 1, 3 },
            { "ex_lip_trill_octave", 102.0, 0, 0 },
            { "ex_yah_desc",          94.0, 1, 2 },
            { "ex_mum_octave",        98.0, 0, 1 },
            { "ex_goog_bridge",       98.0, 0, 0 },
            { "ex_ah_open_5tone",    102.0, 1, 2 },
            { "ex_gee_nay_agility",  118.0, 2, 2 }
        };
        routines.push_back(std::move(r));
    }

    // 20-Minute Extended Warm-Up
    {
        Routine r;
        r.id = "routine_20min";
        r.name = "20 Min — Extended Warm-Up";
        r.description = "Full vocal conditioning with sirens, staccato precision, and sustained vowel stability.";
        r.isBuiltIn = true;
        r.steps = {
            { "ex_hum_5tone",        102.0, 2, 6 },
            { "ex_hum_to_ah",         98.0, 2, 5 },
            { "ex_lip_trill_5tone",  108.0, 1, 3 },
            { "ex_lip_trill_octave", 100.0, 0, 0 },
            { "ex_yah_desc",          94.0, 1, 2 },
            { "ex_mum_octave",        96.0, 0, 1 },
            { "ex_goog_bridge",       96.0, 0, 0 },
            { "ex_octave_siren",      94.0, 0, 0 },
            { "ex_staccato_ha",      104.0, 1, 1 },
            { "ex_ah_open_5tone",    100.0, 1, 2 },
            { "ex_gee_nay_agility",  118.0, 2, 2 },
            { "ex_vowel_sustain",     96.0, 2, 3 }
        };
        routines.push_back(std::move(r));
    }
}

void PresetLibrary::ensureBuiltInsPresent()
{
    PresetLibrary defaults;
    for (const auto& defEx : defaults.exercises)
    {
        if (findExercise(defEx.id) == nullptr)
            exercises.push_back(defEx);
    }
    for (const auto& defR : defaults.routines)
    {
        if (findRoutine(defR.id) == nullptr)
            routines.push_back(defR);
    }
}

bool PresetLibrary::loadFromFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return false;

    const auto text = file.loadFileAsString();
    const auto parsed = juce::JSON::parse(text);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    if (root->hasProperty("profile"))
        profile = profileFromVar(root->getProperty("profile"));

    if (auto* exArr = root->getProperty("exercises").getArray())
    {
        exercises.clear();
        for (const auto& item : *exArr)
        {
            auto ex = exerciseFromVar(item);
            if (ex.id.isNotEmpty() && !ex.notes.empty())
                exercises.push_back(std::move(ex));
        }
    }

    if (auto* rArr = root->getProperty("routines").getArray())
    {
        routines.clear();
        for (const auto& item : *rArr)
        {
            auto r = routineFromVar(item);
            if (r.id.isNotEmpty())
                routines.push_back(std::move(r));
        }
    }

    ensureBuiltInsPresent();
    return true;
}

bool PresetLibrary::saveToFile(const juce::File& file) const
{
    auto parent = file.getParentDirectory();
    if (!parent.exists())
        parent.createDirectory();

    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("profile", profileToVar(profile));

    juce::Array<juce::var> exArr;
    for (const auto& ex : exercises)
        exArr.add(exerciseToVar(ex));
    root->setProperty("exercises", exArr);

    juce::Array<juce::var> rArr;
    for (const auto& r : routines)
        rArr.add(routineToVar(r));
    root->setProperty("routines", rArr);

    const auto json = juce::JSON::toString(juce::var(root), true);
    return file.replaceWithText(json);
}

bool PresetLibrary::loadDefault()
{
    return loadFromFile(getDefaultStorageFile());
}

bool PresetLibrary::saveDefault() const
{
    return saveToFile(getDefaultStorageFile());
}

const Exercise* PresetLibrary::findExercise(const juce::String& id) const noexcept
{
    for (const auto& ex : exercises)
        if (ex.id == id)
            return &ex;
    return nullptr;
}

const Routine* PresetLibrary::findRoutine(const juce::String& id) const noexcept
{
    for (const auto& r : routines)
        if (r.id == id)
            return &r;
    return nullptr;
}

void PresetLibrary::upsertExercise(const Exercise& ex)
{
    for (auto& existing : exercises)
    {
        if (existing.id == ex.id)
        {
            existing = ex;
            return;
        }
    }
    exercises.push_back(ex);
}

bool PresetLibrary::deleteExercise(const juce::String& id)
{
    auto it = std::find_if(exercises.begin(), exercises.end(),
                           [&](const Exercise& e) { return e.id == id; });
    if (it == exercises.end() || it->isBuiltIn)
        return false;

    exercises.erase(it);
    // Clean up references in custom routines
    for (auto& r : routines)
    {
        r.steps.erase(std::remove_if(r.steps.begin(), r.steps.end(),
                                     [&](const RoutineStep& s) { return s.exerciseId == id; }),
                      r.steps.end());
    }
    return true;
}

void PresetLibrary::upsertRoutine(const Routine& routine)
{
    for (auto& existing : routines)
    {
        if (existing.id == routine.id)
        {
            existing = routine;
            return;
        }
    }
    routines.push_back(routine);
}

bool PresetLibrary::deleteRoutine(const juce::String& id)
{
    auto it = std::find_if(routines.begin(), routines.end(),
                           [&](const Routine& r) { return r.id == id; });
    if (it == routines.end() || it->isBuiltIn)
        return false;

    routines.erase(it);
    return true;
}

juce::String PresetLibrary::generateUniqueId(const juce::String& prefix)
{
    return prefix + "_" + juce::String::toHexString(juce::Time::currentTimeMillis())
           + "_" + juce::String(juce::Random::getSystemRandom().nextInt(9999));
}

} // namespace vt
