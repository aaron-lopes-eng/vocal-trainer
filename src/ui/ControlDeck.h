#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/VocalModels.h"
#include "../audio/ExerciseScheduler.h"
#include "../audio/BackingTrackPlayer.h"
#include <functional>

namespace vt
{

class ControlDeck final : public juce::Component
{
public:
    explicit ControlDeck(bool isStandaloneApp);

    void syncFromProfile(const UserProfile& profile);
    void refreshLanguage();
    void updateTransportState(const SchedulerSnapshot& snap,
                              bool studioModeActive,
                              const BackingTrackSnapshot& songSnap,
                              bool isRecording,
                              double recordingSeconds);

    std::function<void()> onPlayPause;
    std::function<void()> onStop;
    std::function<void()> onToggleRecord;
    std::function<void()> onRepeatKey;
    std::function<void(int delta)> onStepKey;
    std::function<void(int delta)> onStepExercise;
    std::function<void(double bpm)> onBpmChanged;
    std::function<void(bool loop)> onLoopToggled;
    std::function<void(const UserProfile& updated)> onProfileChanged;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    bool standaloneMode = true;
    UserProfile currentProfile;
    bool updatingProgrammatically = false;

    // Row 1: Transport
    juce::TextButton playPauseButton { "Play (Space)" };
    juce::TextButton stopButton { "Stop" };
    juce::TextButton recordButton { "Rec" };
    juce::TextButton repeatKeyButton { "Repeat Key (R)" };
    juce::TextButton keyDownButton { "Key -" };
    juce::TextButton keyUpButton { "Key +" };
    juce::TextButton prevExButton { "< Ex" };
    juce::TextButton nextExButton { "Ex >" };
    juce::ToggleButton loopToggle { "Loop" };

    juce::Label bpmLabel { {}, "BPM" };
    juce::Slider bpmSlider;
    juce::Label progressTimeLabel;

    // Row 2: Voice Range & Audio Settings
    juce::Label voiceLabel { {}, "Voice" };
    juce::ComboBox voicePresetBox;

    juce::Label rangeLabel { {}, "Range" };
    juce::ComboBox lowNoteBox;
    juce::ComboBox highNoteBox;

    juce::Label bridgeLabel { {}, "P1/P2" };
    juce::ComboBox p1Box;
    juce::ComboBox p2Box;

    juce::Label pianoVolLabel { {}, "Piano" };
    juce::Slider pianoVolSlider;

    juce::Label gateLabel { {}, "Gate" };
    juce::Slider gateSlider;

    juce::ComboBox inputChanBox;
    juce::ToggleButton monitorToggle { "Monitor" };

    void populateNoteBox(juce::ComboBox& box, int minMidi, int maxMidi);
    void emitProfileChange();
};

} // namespace vt
