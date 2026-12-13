#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../audio/BackingTrackPlayer.h"
#include <functional>

namespace vt
{

// Full-width media transport bar for Song Practice:
// interactive timeline scrubber with visual A/B loop markers, restart,
// -10s/-5s/+5s/+10s skip, play/pause, stop, mute, and one-click Rec + Track
// (records dry mic only to WAV while playing the backing track in sync).
class SongTransportBar final : public juce::Component
{
public:
    SongTransportBar();

    void refreshLanguage();
    void updateState(const BackingTrackSnapshot& snap,
                     const juce::String& sourceUrl,
                     bool isRecording,
                     double recordingSeconds,
                     bool hasTakeRegion = false,
                     double takeStartSec = 0.0,
                     double takeEndSec = 0.0);

    std::function<void()> onRestart;
    std::function<void(double deltaSec)> onSkip;
    std::function<void()> onPlayPause;
    std::function<void()> onStop;
    std::function<void()> onToggleRecWithTrack;
    std::function<void(double sec)> onSeek;
    std::function<void()> onSetA;
    std::function<void()> onSetB;
    std::function<void(bool enabled)> onLoopToggled;
    std::function<void()> onClearLoop;
    std::function<void()> onToggleMute;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    BackingTrackSnapshot latestSnap;
    juce::String latestSourceUrl;
    bool latestRecording = false;
    double latestRecSeconds = 0.0;
    bool latestHasTakeRegion = false;
    double latestTakeStartSec = 0.0;
    double latestTakeEndSec = 0.0;
    bool scrubbingTimeline = false;

    juce::Rectangle<float> timelineRect;

    juce::TextButton restartBtn { "|<" };
    juce::TextButton back10Btn  { "-10s" };
    juce::TextButton back5Btn   { "-5s" };
    juce::TextButton playPauseBtn;
    juce::TextButton stopBtn;
    juce::TextButton fwd5Btn    { "+5s" };
    juce::TextButton fwd10Btn   { "+10s" };
    juce::TextButton recTrackBtn;

    juce::TextButton setABtn;
    juce::TextButton setBBtn;
    juce::ToggleButton loopToggle;
    juce::TextButton clearABBtn;
    juce::TextButton muteBtn;
    juce::TextButton openYtBtn;

    void seekAtMouseX(float x);
    static juce::String formatMmSs(double sec);
};

} // namespace vt
