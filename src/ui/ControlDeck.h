#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/VocalModels.h"
#include "../audio/ExerciseScheduler.h"
#include "../audio/BackingTrackPlayer.h"
#include <functional>

namespace vt
{

// Surgical patch containing ONLY fields owned by ControlDeck
// (prevents clobbering language, lessonNotes, or unrelated profile fields).
struct ControlDeckPatch
{
    juce::String voiceTypeName;
    int lowMidiNote = 45;
    int highMidiNote = 69;
    int passaggio1Midi = 59;
    int passaggio2Midi = 64;
    float guideVolume = 0.65f;
    float backingVolume = 0.75f;
    float inputGainDb = 0.0f;
    float noiseGateDb = -46.0f;
    InputChannelMode inputChannelMode = InputChannelMode::StereoSum;
    bool monitorDry = false;
};

void applyControlDeckPatch(UserProfile& target, const ControlDeckPatch& patch);

class ControlDeck final : public juce::Component
{
public:
    explicit ControlDeck(bool isStandaloneApp);

    void setStudioMode(bool isStudio);
    int getPreferredHeight() const noexcept { return studioMode ? 46 : 82; }

    void syncFromProfile(const UserProfile& profile);
    void refreshLanguage();
    void updateTransportState(const SchedulerSnapshot& snap,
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
    std::function<void(const ControlDeckPatch& patch)> onSettingsChanged;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    bool standaloneMode = true;
    bool studioMode = false;
    ControlDeckPatch currentPatch;
    bool updatingProgrammatically = false;

    // Row 1: Exercise Transport (hidden in Studio mode — SongTransportBar owns transport there)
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

    // Row 2: Voice Range & Audio Controls (always visible; swaps Piano Vol <-> Track Vol)
    juce::Label voiceLabel { {}, "Voice" };
    juce::ComboBox voicePresetBox;

    juce::Label rangeLabel { {}, "Range" };
    juce::ComboBox lowNoteBox;
    juce::ComboBox highNoteBox;

    juce::Label bridgeLabel { {}, "P1/P2" };
    juce::ComboBox p1Box;
    juce::ComboBox p2Box;

    juce::Label micVolLabel { {}, "Mic" };
    juce::Slider micVolSlider;

    juce::Label volLabel { {}, "Piano" };
    juce::Slider volSlider;

    juce::Label gateLabel { {}, "Gate" };
    juce::Slider gateSlider;

    juce::ComboBox inputChanBox;
    juce::ToggleButton monitorToggle { "Monitor" };

    void populateNoteBox(juce::ComboBox& box, int minMidi, int maxMidi);
    void emitSettingsChange();
    void updateVolumeSliderBinding();
};

} // namespace vt
