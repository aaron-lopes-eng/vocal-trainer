#include "audio/PitchDetector.h"
#include "audio/PianoGuideSynth.h"
#include "audio/ExerciseScheduler.h"
#include "model/PresetLibrary.h"
#include "model/Localization.h"
#include <cmath>
#include <iostream>
#include <vector>

namespace
{

constexpr double kTwoPi = 6.28318530717958647692;
int gFailures = 0;

void check(bool cond, const std::string& msg)
{
    if (!cond)
    {
        std::cerr << "[FAIL] " << msg << "\n";
        ++gFailures;
    }
    else
    {
        std::cout << "[PASS] " << msg << "\n";
    }
}

std::vector<float> synthesizeVocalTone(double freqHz, double sampleRate, size_t numSamples)
{
    std::vector<float> buf(numSamples, 0.0f);
    for (size_t i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        // Realistic vocal-like harmonic spectrum (strong 2nd & 3rd harmonics)
        const double s = 0.50 * std::sin(kTwoPi * freqHz * t)
                       + 0.35 * std::sin(kTwoPi * 2.0 * freqHz * t + 0.4)
                       + 0.22 * std::sin(kTwoPi * 3.0 * freqHz * t + 1.1)
                       + 0.10 * std::sin(kTwoPi * 4.0 * freqHz * t);
        buf[i] = static_cast<float>(s * 0.45);
    }
    return buf;
}

void testPitchDetector()
{
    constexpr double sr = 48000.0;
    vt::PitchDetector det(2048);
    det.prepare(sr);
    det.setNoiseGateDb(-46.0f);

    // Test across vocal range A2 (45) to C6 (84)
    const int testMidis[] = { 45, 48, 52, 57, 60, 64, 69, 76, 84 };
    for (int midi : testMidis)
    {
        det.reset();
        const double expectedHz = vt::midiToHz(static_cast<double>(midi));
        const auto tone = synthesizeVocalTone(expectedHz, sr, 2048);

        // Run 3 frames to exercise median smoothing too
        vt::PitchResult res;
        for (int f = 0; f < 3; ++f)
            res = det.processBlock(tone.data(), tone.size());

        const double centsErr = std::abs((res.midiNote - static_cast<double>(midi)) * 100.0);
        check(res.voiced && res.nearestMidiNote == midi && centsErr < 3.0,
              "PitchDetector harmonic tone " + vt::midiToNoteName(midi).toStdString()
                  + " (" + std::to_string(expectedHz) + " Hz) -> err=" + std::to_string(centsErr) + " ct");
    }

    // Silence should be unvoiced
    det.reset();
    std::vector<float> silence(2048, 0.0f);
    auto silRes = det.processBlock(silence.data(), silence.size());
    check(!silRes.voiced, "PitchDetector rejects silence");

    // Low-level noise below gate should be unvoiced
    det.reset();
    std::vector<float> quietNoise(2048, 0.0f);
    juce::Random rng(42);
    for (auto& s : quietNoise)
        s = (rng.nextFloat() * 2.0f - 1.0f) * 0.001f;
    auto quietRes = det.processBlock(quietNoise.data(), quietNoise.size());
    check(!quietRes.voiced, "PitchDetector rejects quiet room noise below gate");

    // Unvoiced breathy noise (loud white noise) should fail clarity check
    det.reset();
    std::vector<float> breathNoise(2048, 0.0f);
    for (auto& s : breathNoise)
        s = (rng.nextFloat() * 2.0f - 1.0f) * 0.3f;
    auto breathRes = det.processBlock(breathNoise.data(), breathNoise.size());
    check(!breathRes.voiced, "PitchDetector rejects loud unvoiced breath noise");
}

void testPresetsAndJsonRoundTrip()
{
    vt::PresetLibrary lib;
    check(lib.getRoutines().size() == 4, "Built-in library has 4 duration-tiered warm-up routines (5/10/15/20m)");
    check(lib.getExercises().size() >= 12, "Built-in library has core Jacobs-style exercises and utility drills");

    const auto checkRoutineMinutes = [&](const juce::String& id, double minMin, double maxMin)
    {
        const auto* r = lib.findRoutine(id);
        check(r != nullptr, "Routine exists: " + id.toStdString());
        if (r != nullptr)
        {
            const double mins = vt::estimateRoutineDurationSeconds(*r, lib.getExercises(), lib.getProfile()) / 60.0;
            check(mins >= minMin && mins <= maxMin,
                  id.toStdString() + " estimated duration = " + std::to_string(mins) + " min (expected "
                      + std::to_string(minMin) + "-" + std::to_string(maxMin) + ")");
        }
    };

    checkRoutineMinutes("routine_5min",  3.5, 6.5);
    checkRoutineMinutes("routine_10min", 8.0, 12.0);
    checkRoutineMinutes("routine_15min", 13.0, 17.5);
    checkRoutineMinutes("routine_20min", 17.5, 23.0);

    // Add custom exercise + routine and verify JSON round-trip
    vt::Exercise customEx;
    customEx.id = "ex_test_custom";
    customEx.name = "Teacher Custom Scale";
    customEx.syllableCue = "Nay";
    customEx.notes = { {0, 0.5}, {4, 0.5}, {7, 0.5}, {4, 0.5}, {0, 1.0} };
    customEx.defaultBpm = 112.0;
    customEx.isBuiltIn = false;
    lib.upsertExercise(customEx);

    vt::Routine customRoutine;
    customRoutine.id = "routine_test_custom";
    customRoutine.name = "Lesson Homework";
    customRoutine.steps = { { "ex_test_custom", 116.0, 0, 0 } };
    customRoutine.isBuiltIn = false;
    lib.upsertRoutine(customRoutine);

    auto prof = lib.getProfile();
    prof.lowMidiNote = 48;
    prof.highMidiNote = 72;
    prof.passaggio1Midi = 62;
    lib.setProfile(prof);

    const auto tmpFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("vocal_trainer_test_library.json");
    check(lib.saveToFile(tmpFile), "PresetLibrary saves JSON to temp file");

    vt::PresetLibrary loaded;
    check(loaded.loadFromFile(tmpFile), "PresetLibrary loads JSON from temp file");
    check(loaded.findExercise("ex_test_custom") != nullptr, "Custom exercise survives JSON round-trip");
    check(loaded.findRoutine("routine_test_custom") != nullptr, "Custom routine survives JSON round-trip");
    check(loaded.getProfile().lowMidiNote == 48 && loaded.getProfile().passaggio1Midi == 62,
          "User profile range & passaggio survive JSON round-trip");

    tmpFile.deleteFile();
}

void testSchedulerAndSynth()
{
    vt::PresetLibrary lib;
    vt::PianoGuideSynth synth;
    constexpr double sr = 48000.0;
    synth.prepare(sr);

    vt::ExerciseScheduler sched;
    sched.setProfile(lib.getProfile());
    const auto* r10 = lib.findRoutine("routine_10min");
    check(r10 != nullptr, "Loaded 10-min default routine");
    if (r10 == nullptr) return;

    sched.loadRoutine(*r10, lib.getExercises());
    sched.play();

    auto snap0 = sched.getSnapshot(4.0, 8.0);
    check(snap0.playing && snap0.totalExercises == 6 && !snap0.visibleTargets.empty(),
          "Scheduler initializes playing snapshot with visible target notes");

    // Verify two-chord transition between key 0 (closing chord) and key 1 (next-key opening chord)
    int chordCueCount = 0;
    bool foundTwoChordTransition = false;
    for (size_t i = 0; i < snap0.visibleTargets.size(); ++i)
    {
        if (snap0.visibleTargets[i].isChordCue)
        {
            ++chordCueCount;
            if (i > 0 && snap0.visibleTargets[i - 1].isChordCue
                && snap0.visibleTargets[i].keyRootMidi == snap0.visibleTargets[i - 1].keyRootMidi + 1)
            {
                foundTwoChordTransition = true;
            }
        }
    }
    check(chordCueCount >= 3 && foundTwoChordTransition,
          "Scheduler emits two-chord transition (last-note chord -> next-key chord) between exercise parts");

    // Advance 6 seconds of audio and confirm synth produces clean, non-NaN audio
    std::vector<float> outL(512, 0.0f);
    std::vector<float> outR(512, 0.0f);
    double maxAmp = 0.0;
    bool finite = true;

    const int blocks = static_cast<int>((6.0 * sr) / 512.0);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill(outL.begin(), outL.end(), 0.0f);
        std::fill(outR.begin(), outR.end(), 0.0f);
        sched.advance(512, sr, synth);
        synth.renderAndAdd(outL.data(), outR.data(), 512, 0.7f);
        for (int i = 0; i < 512; ++i)
        {
            if (!std::isfinite(outL[static_cast<size_t>(i)]) || !std::isfinite(outR[static_cast<size_t>(i)]))
                finite = false;
            maxAmp = std::max(maxAmp, static_cast<double>(std::abs(outL[static_cast<size_t>(i)])));
        }
    }

    check(finite && maxAmp > 0.01 && maxAmp <= 1.0,
          "PianoGuideSynth renders audible, finite, non-clipping audio (peak=" + std::to_string(maxAmp) + ")");

    auto snapAfter = sched.getSnapshot(4.0, 4.0);
    check(snapAfter.keyIndex >= 1, "Scheduler auto-transposes to next key after 6s");

    const int keyBeforeRepeat = snapAfter.keyIndex;
    sched.repeatCurrentKey(&synth);
    auto snapRepeat = sched.getSnapshot(4.0, 4.0);
    check(snapRepeat.keyIndex == keyBeforeRepeat, "repeatCurrentKey keeps same key index");

    sched.stepKeyDelta(+1, &synth);
    auto snapStepped = sched.getSnapshot(4.0, 4.0);
    check(snapStepped.keyIndex == keyBeforeRepeat + 1, "stepKeyDelta(+1) advances key by 1");

    sched.stepExerciseDelta(+1, &synth);
    auto snapNextEx = sched.getSnapshot(4.0, 4.0);
    check(snapNextEx.exerciseIndex == 1 && snapNextEx.keyIndex == 0,
          "stepExerciseDelta(+1) jumps to next routine exercise at key 0");
}

void testLocalizationAndUtf8()
{
    auto& loc = vt::Localization::get();

    // 1. Auto resolves to EnUS or PtBR
    loc.setLanguagePreference(vt::Language::Auto);
    const auto activeAuto = loc.getActiveLanguage();
    check(activeAuto == vt::Language::EnUS || activeAuto == vt::Language::PtBR,
          "Language::Auto resolves cleanly to supported locale (en-US or pt-BR)");

    // 2. en-US em-dash is true Unicode U+2014 (no Latin-1 mojibake 0x00E2)
    loc.setLanguagePreference(vt::Language::EnUS);
    vt::PresetLibrary enLib;
    const auto* r5En = enLib.findRoutine("routine_5min");
    check(r5En != nullptr && r5En->name.containsChar(0x2014) && !r5En->name.containsChar(0x00E2),
          "en-US routine name uses true UTF-8 em-dash (U+2014) with zero mojibake");

    // 3. pt-BR strings contain proper Portuguese accented characters (U+00E1, U+00E7, U+00E3, U+00ED)
    loc.setLanguagePreference(vt::Language::PtBR);
    enLib.refreshBuiltInLocalization();
    const auto* r5Pt = enLib.findRoutine("routine_5min");
    check(r5Pt != nullptr && r5Pt->name.containsChar(0x2014) && r5Pt->name.containsChar(0x00E1)
              && !r5Pt->name.containsChar(0x00E2),
          "pt-BR routine name properly encodes 'Rápido' and em-dash with zero mojibake");

    const auto ptExercisesTab = vt::tr("tab.exercises");
    check(ptExercisesTab.containsChar(0x00ED) && !ptExercisesTab.containsChar(0x00C3),
          "pt-BR UI translation properly encodes 'Exercícios' in UTF-8");

    // 4. Language preference survives JSON round-trip
    auto prof = enLib.getProfile();
    prof.language = vt::Language::PtBR;
    enLib.setProfile(prof);
    const auto tmpFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("vocal_trainer_i18n_test.json");
    check(enLib.saveToFile(tmpFile), "Saves language preference to JSON");

    loc.setLanguagePreference(vt::Language::EnUS);
    vt::PresetLibrary loaded;
    check(loaded.loadFromFile(tmpFile) && loaded.getProfile().language == vt::Language::PtBR
              && loc.getActiveLanguage() == vt::Language::PtBR,
          "Loading JSON restores pt-BR language preference and localizes built-ins");
    tmpFile.deleteFile();

    // Restore Auto
    loc.setLanguagePreference(vt::Language::Auto);
}

} // namespace

int main()
{
    testPitchDetector();
    testPresetsAndJsonRoundTrip();
    testSchedulerAndSynth();
    testLocalizationAndUtf8();

    if (gFailures == 0)
    {
        std::cout << "\nALL VOCAL TRAINER TESTS PASSED!\n";
        return 0;
    }

    std::cerr << "\n" << gFailures << " TEST(S) FAILED!\n";
    return 1;
}
