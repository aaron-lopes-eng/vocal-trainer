#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../audio/PitchDetector.h"
#include "../audio/ExerciseScheduler.h"
#include "../model/Localization.h"
#include <functional>

namespace vt
{

class TopMeterBar final : public juce::Component
{
public:
    explicit TopMeterBar(bool showAudioSettingsButton);

    void updateReadout(const PitchResult& pitch,
                       float inputPeak,
                       float noiseGateDb,
                       const SchedulerSnapshot& sched,
                       bool songModeActive,
                       bool takePlaybackActive);

    void setEditorToggleState(bool editorOpen);
    void syncLanguage(Language pref);
    void refreshLanguage();

    std::function<void()> onAudioSettingsClicked;
    std::function<void()> onToggleEditorClicked;
    std::function<void(Language newPref)> onLanguageChanged;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    PitchResult latestPitch;
    float latestPeak = 0.0f;
    float latestGateDb = -46.0f;
    double smoothedCents = 0.0;
    bool hasTarget = false;
    double targetMidi = 0.0;
    PracticeMode practiceMode = PracticeMode::Routine;
    bool inSongMode = false;
    bool inTakePlayback = false;
    bool isEditorOpen = false;
    bool updatingLangBox = false;

    juce::Label languageLabel;
    juce::ComboBox languageBox;
    juce::TextButton editorButton;
    juce::TextButton audioButton;
    bool showAudioButton = true;
};

} // namespace vt
