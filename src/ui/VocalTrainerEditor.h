#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../audio/VocalTrainerProcessor.h"
#include "../audio/PitchDetector.h"
#include "../audio/VocalMetrics.h"
#include "Theme.h"
#include "TopMeterBar.h"
#include "PitchGraphComponent.h"
#include "RoutineSidebar.h"
#include "SongTransportBar.h"
#include "ControlDeck.h"
#include "ExerciseEditorComponent.h"
#include <vector>

namespace vt
{

class VocalTrainerEditor final : public juce::AudioProcessorEditor,
                                 public juce::FileDragAndDropTarget,
                                 public juce::TextDragAndDropTarget,
                                 private juce::Timer
{
public:
    explicit VocalTrainerEditor(VocalTrainerProcessor& proc);
    ~VocalTrainerEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    // Global drag-and-drop (drop local audio or YouTube URL anywhere on app)
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int, int) override;
    bool isInterestedInTextDrag(const juce::String& text) override;
    void textDropped(const juce::String& text, int, int) override;

private:
    VocalTrainerProcessor& processor;
    theme::VocalLookAndFeel lookAndFeel;
    bool isStandalone = true;
    bool editorOverlayOpen = false;
    bool studioModeActive = false;

    // Synced backing track metadata captured when recording with a song
    bool recordingWithBacking = false;
    juce::String recBackingFilePath;
    double recBackingStartSec = 0.0;
    float recBackingTranspose = 0.0f;
    double recBackingSpeed = 1.0;

    // Currently pinned take for click-to-play seek on piano roll
    TakeItem activePinnedTake;
    bool wasTakePlayingLastFrame = false;
    bool playingTakeWithBacking = false;
    bool pauseBackingWhenTakeEnds = false;

    // Smart non-drifting timeline clock (only advances while playing, recording, or singing)
    double graphTimeSec = 0.0;
    double lastTimerWallSec = 0.0;
    double voiceActivityTailSec = 0.0;

    // Rolling pitch analysis buffer (runs off the audio thread at 60Hz)
    PitchDetector pitchDetector { 2048 };
    VocalMetrics vocalMetrics;
    std::vector<float> rollingRing;
    std::vector<float> tempReadBuf;
    double preparedSampleRate = 48000.0;
    double startTimeSeconds = 0.0;

    // UI Components
    std::unique_ptr<TopMeterBar> topBar;
    std::unique_ptr<RoutineSidebar> sidebar;
    std::unique_ptr<PitchGraphComponent> pitchGraph;
    std::unique_ptr<SongTransportBar> songTransportBar;
    std::unique_ptr<ControlDeck> controlDeck;
    std::unique_ptr<ExerciseEditorComponent> exerciseEditor;

    void timerCallback() override;
    void toggleCustomEditor();
    void toggleTakeRecording(bool withBackingTrack);
    void playTake(const TakeItem& take, bool withBacking, double startOffsetSec = 0.0);
    void stopTakePlayback();
    bool isPinnedTakeLinkedToCurrentBacking() const;
    double getPinnedTakeDuration() const;
    double backingSecToTakeSec(double backingSec) const;
    void seekBackingAndSyncTake(double backingSec);
    void toggleStudioPlayPause();
    void openStandaloneAudioSettings();
    void reloadActiveSelection();
    void applyLanguageChange(Language newPref);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalTrainerEditor)
};

} // namespace vt
