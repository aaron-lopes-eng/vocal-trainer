#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../audio/PitchDetector.h"
#include "../audio/ExerciseScheduler.h"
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
                       const SchedulerSnapshot& sched);

    void setEditorToggleState(bool editorOpen);

    std::function<void()> onAudioSettingsClicked;
    std::function<void()> onToggleEditorClicked;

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

    juce::TextButton editorButton { "Customize" };
    juce::TextButton audioButton { "Audio I/O" };
    bool showAudioButton = true;
};

} // namespace vt
