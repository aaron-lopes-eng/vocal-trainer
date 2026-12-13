#include "PresetLibrary.h"
#include "Localization.h"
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

void applyLocalizedExerciseText(Exercise& ex)
{
    if (!ex.isBuiltIn)
        return;

    const auto nameKey = "ex." + ex.id + ".name";
    const auto cueKey  = "ex." + ex.id + ".cue";
    const auto tipKey  = "ex." + ex.id + ".tip";

    const auto locName = tr(nameKey.toRawUTF8());
    const auto locCue  = tr(cueKey.toRawUTF8());
    const auto locTip  = tr(tipKey.toRawUTF8());

    if (locName != nameKey) ex.name = locName;
    if (locCue  != cueKey)  ex.syllableCue = locCue;
    if (locTip  != tipKey)  ex.techniqueTip = locTip;
}

void applyLocalizedRoutineText(Routine& r)
{
    if (!r.isBuiltIn)
        return;

    const auto nameKey = "routine." + r.id + ".name";
    const auto descKey = "routine." + r.id + ".desc";

    const auto locName = tr(nameKey.toRawUTF8());
    const auto locDesc = tr(descKey.toRawUTF8());

    if (locName != nameKey) r.name = locName;
    if (locDesc != descKey) r.description = locDesc;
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
        ex.notes = makePattern({ 0, 4, 0, 7, 0, 12, 7, 4, 0 }, 0.75, 1.25);
        ex.defaultBpm = 96.0;
        ex.rangeTrimLow = 0;
        ex.rangeTrimHigh = 1;
        ex.isBuiltIn = true;
        exercises.push_back(std::move(ex));
    }

    // Four Jacobs-style duration-tiered warm-up routines (5 / 10 / 15 / 20 min)
    {
        Routine r;
        r.id = "routine_5min";
        r.isBuiltIn = true;
        r.steps = {
            { "ex_hum_5tone",        112.0, 3, 6 },
            { "ex_lip_trill_5tone",  118.0, 2, 4 },
            { "ex_mum_octave",       108.0, 1, 2 },
            { "ex_ah_open_5tone",    114.0, 2, 4 }
        };
        routines.push_back(std::move(r));
    }

    {
        Routine r;
        r.id = "routine_10min";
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

    {
        Routine r;
        r.id = "routine_15min";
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

    {
        Routine r;
        r.id = "routine_20min";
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

    refreshBuiltInLocalization();
}

void PresetLibrary::refreshBuiltInLocalization()
{
    for (auto& ex : exercises)
        applyLocalizedExerciseText(ex);
    for (auto& r : routines)
        applyLocalizedRoutineText(r);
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

    Localization::get().setLanguagePreference(profile.language);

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

    if (auto* sArr = root->getProperty("songs").getArray())
    {
        songs.clear();
        for (const auto& item : *sArr)
        {
            auto s = songItemFromVar(item);
            if (s.id.isNotEmpty() && s.filePath.isNotEmpty())
                songs.push_back(std::move(s));
        }
    }

    if (auto* tArr = root->getProperty("takes").getArray())
    {
        takes.clear();
        for (const auto& item : *tArr)
        {
            auto t = takeItemFromVar(item);
            if (t.id.isNotEmpty() && t.wavFilePath.isNotEmpty())
                takes.push_back(std::move(t));
        }
    }

    ensureBuiltInsPresent();
    refreshBuiltInLocalization();
    return true;
}

bool PresetLibrary::saveToFile(const juce::File& file) const
{
    auto parent = file.getParentDirectory();
    if (!parent.exists())
        parent.createDirectory();

    auto* root = new juce::DynamicObject();
    root->setProperty("version", 2);
    root->setProperty("profile", profileToVar(profile));

    juce::Array<juce::var> exArr;
    for (const auto& ex : exercises)
        exArr.add(exerciseToVar(ex));
    root->setProperty("exercises", exArr);

    juce::Array<juce::var> rArr;
    for (const auto& r : routines)
        rArr.add(routineToVar(r));
    root->setProperty("routines", rArr);

    juce::Array<juce::var> sArr;
    for (const auto& s : songs)
        sArr.add(songItemToVar(s));
    root->setProperty("songs", sArr);

    juce::Array<juce::var> tArr;
    for (const auto& t : takes)
        tArr.add(takeItemToVar(t));
    root->setProperty("takes", tArr);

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

const SongItem* PresetLibrary::findSong(const juce::String& id) const noexcept
{
    for (const auto& s : songs)
        if (s.id == id)
            return &s;
    return nullptr;
}

const TakeItem* PresetLibrary::findTake(const juce::String& id) const noexcept
{
    for (const auto& t : takes)
        if (t.id == id)
            return &t;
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

void PresetLibrary::upsertSong(const SongItem& song)
{
    for (auto& existing : songs)
    {
        if (existing.id == song.id || (song.filePath.isNotEmpty() && existing.filePath == song.filePath))
        {
            existing = song;
            return;
        }
    }
    songs.insert(songs.begin(), song);
}

bool PresetLibrary::deleteSong(const juce::String& id)
{
    auto it = std::find_if(songs.begin(), songs.end(),
                           [&](const SongItem& s) { return s.id == id; });
    if (it == songs.end())
        return false;
    songs.erase(it);
    return true;
}

void PresetLibrary::addTake(const TakeItem& take)
{
    takes.insert(takes.begin(), take);
}

bool PresetLibrary::deleteTake(const juce::String& id)
{
    auto it = std::find_if(takes.begin(), takes.end(),
                           [&](const TakeItem& t) { return t.id == id; });
    if (it == takes.end())
        return false;
    takes.erase(it);
    return true;
}

juce::String PresetLibrary::generateUniqueId(const juce::String& prefix)
{
    return prefix + "_" + juce::String::toHexString(juce::Time::currentTimeMillis())
           + "_" + juce::String(juce::Random::getSystemRandom().nextInt(9999));
}

} // namespace vt
