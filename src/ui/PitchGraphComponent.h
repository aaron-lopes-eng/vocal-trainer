#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../audio/PitchDetector.h"
#include "../audio/ExerciseScheduler.h"
#include "../audio/BackingTrackPlayer.h"
#include "../audio/TakeRecorder.h"
#include "../audio/VocalMetrics.h"
#include "../model/VocalModels.h"
#include <deque>
#include <functional>
#include <utility>
#include <vector>

namespace vt
{

class PitchGraphComponent final : public juce::Component,
                                  private juce::ScrollBar::Listener
{
public:
    PitchGraphComponent();
    ~PitchGraphComponent() override;

    void setUserProfile(const UserProfile& profile);
    void pushFrame(double nowSec, const PitchResult& pitch, const SchedulerSnapshot& sched);
    void setMetrics(const VocalMetricsSnapshot& metrics);
    void setSongModeStatus(bool active, const BackingTrackSnapshot& songSnap);
    void setScaleHighlight(int rootPitchClass, bool isMinor);
    void setPinnedTake(const juce::String& takeTitle, const std::vector<RecordedPitchPoint>& points);
    void clearPinnedTake();
    void setTakeOverlay(const std::vector<RecordedPitchPoint>& points, bool isGhost);
    void updateTakePlaybackPosition(bool playing, double posSec);
    void clearTrace();
    void clearAll();
    void refreshLanguage();
    void resetToLiveView();

    // Returns { pastSec, futureSec } currently needed for scheduler target-note visuals
    std::pair<double, double> getRequiredSnapshotWindow() const noexcept;

    std::function<void(int midiNote, bool isNoteOn)> onPianoKeyTriggered;
    std::function<void()> onResetMetricsClicked;
    std::function<void()> onClearRollClicked;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct TracePoint
    {
        double timeSec = 0.0;
        double midiNote = 0.0;
        double centsError = 0.0;
        bool voiced = false;
        bool hasTarget = false;
    };

    static constexpr int kPianoWidth = 66;
    static constexpr int kScrollBarSize = 12;
    static constexpr double kMinMidi = 24.0;
    static constexpr double kMaxMidi = 108.0;
    static constexpr double kMaxPastHistorySec = 120.0;
    static constexpr double kMaxFuturePreviewSec = 60.0;
    static constexpr double kPlayheadAnchorFrac = 0.55;

    UserProfile userProfile;
    SchedulerSnapshot latestSched;
    PitchResult latestPitch;
    VocalMetricsSnapshot latestMetrics;
    BackingTrackSnapshot latestSongSnap;
    bool songModeActive = false;
    int scaleRootPitchClass = -1;
    bool scaleIsMinor = false;

    std::vector<RecordedPitchPoint> playbackTakeTrace;
    juce::String pinnedTakeTitle;
    std::vector<RecordedPitchPoint> ghostTakeTrace;
    bool takePlaying = false;
    double takePlaybackPosSec = 0.0;

    double latestNowSec = 0.0;

    std::deque<TracePoint> trace;

    // 2D Viewport (vertical pitch + horizontal time)
    double centerMidi = 57.0;
    double visibleSemitones = 28.0;
    double viewTimeOffsetSec = 0.0;   // 0.0 = live follow; < 0 = past; > 0 = future
    double visibleSeconds = 8.4;      // Horizontal zoom span in seconds
    double manualScrollHoldSec = 0.0;

    // Direct drag-panning state
    bool isPanning = false;
    juce::Point<float> panStartMouse;
    double panStartCenterMidi = 57.0;
    double panStartTimeOffset = 0.0;

    // Interactive piano preview tracking
    int pressedPianoMidi = -1;

    // Scrollbars & floating overlay buttons
    juce::ScrollBar vScroll { true };
    juce::ScrollBar hScroll { false };
    juce::TextButton followLiveBtn;
    juce::TextButton clearRollBtn;
    juce::TextButton resetMetricsBtn;
    bool updatingScrollBars = false;

    void scrollBarMoved(juce::ScrollBar* bar, double newRangeStart) override;
    void clampViewport() noexcept;
    void syncScrollBars();

    juce::Rectangle<float> getPianoArea() const noexcept;
    juce::Rectangle<float> getGraphArea() const noexcept;

    float midiToY(double midi, juce::Rectangle<float> graphArea) const noexcept;
    int yToMidi(float y, juce::Rectangle<float> graphArea) const noexcept;
    float relSecToX(double relSec, juce::Rectangle<float> graphArea) const noexcept;

    static bool isBlackKey(int midi) noexcept;
    bool isMidiInHighlightScale(int midi) const noexcept;
    static juce::Colour colorForCentsError(double absCents, bool hasTarget) noexcept;

    void drawPianoStrip(juce::Graphics& g, juce::Rectangle<float> pianoArea) const;
    void drawGridAndMarkers(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawTargets(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawTakeOverlays(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawPitchTrace(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawExerciseBanner(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawMetricsPill(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
};

} // namespace vt
