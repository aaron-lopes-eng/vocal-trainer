#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../audio/VocalTrainerProcessor.h"
#include "../audio/PitchDetector.h"
#include "Theme.h"
#include "TopMeterBar.h"
#include "PitchGraphComponent.h"
#include "RoutineSidebar.h"
#include "ControlDeck.h"
#include "ExerciseEditorComponent.h"
#include <vector>

namespace vt
{

class VocalTrainerEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit VocalTrainerEditor(VocalTrainerProcessor& proc);
    ~VocalTrainerEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    VocalTrainerProcessor& processor;
    theme::VocalLookAndFeel lookAndFeel;
    bool isStandalone = true;
    bool editorOverlayOpen = false;

    // Rolling pitch analysis buffer (runs off the audio thread at 60Hz)
    PitchDetector pitchDetector { 2048 };
    std::vector<float> rollingRing;
    std::vector<float> tempReadBuf;
    double preparedSampleRate = 48000.0;
    double startTimeSeconds = 0.0;

    // UI Components
    std::unique_ptr<TopMeterBar> topBar;
    std::unique_ptr<RoutineSidebar> sidebar;
    std::unique_ptr<PitchGraphComponent> pitchGraph;
    std::unique_ptr<ControlDeck> controlDeck;
    std::unique_ptr<ExerciseEditorComponent> exerciseEditor;

    void timerCallback() override;
    void toggleCustomEditor();
    void openStandaloneAudioSettings();
    void reloadActiveSelection();
    void applyLanguageChange(Language newPref);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalTrainerEditor)
};

} // namespace vt
