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
    void pushFrame(double graphTimeSec,
                   const PitchResult& pitch,
                   const SchedulerSnapshot& sched,
                   float inputPeakAmp,
                   bool recordingActive,
                   bool timelineAdvancing);
    void setMetrics(const VocalMetricsSnapshot& metrics);
    void setSongModeStatus(bool active, const BackingTrackSnapshot& songSnap);
    void setScaleHighlight(int rootPitchClass, bool isMinor);
    void setPinnedTake(const juce::String& takeTitle,
                       const std::vector<RecordedPitchPoint>& points,
                       double songStartOffsetSec = 0.0,
                       double knownDurationSec = 0.0);
    void clearPinnedTake();
    bool hasPinnedTake() const noexcept { return !playbackTakeTrace.empty(); }
    void setTakeOverlay(const std::vector<RecordedPitchPoint>& points, bool isGhost);
    void updateTakePlaybackPosition(bool playing, double posSec);
    void seekPinnedTakeView(double takeSec, bool recenterViewport = true);
    void scrollLiveTraceToSongTime(double songSec);
    double getPinnedTakeCursorSec() const noexcept { return pinnedTakeCursorSec; }
    void clearTrace();
    void clearAll();
    void refreshLanguage();
    void resetToLiveView();

    // Returns { pastSec, futureSec } currently needed for scheduler target-note visuals
    std::pair<double, double> getRequiredSnapshotWindow() const noexcept;

    std::function<void(int midiNote, bool isNoteOn)> onPianoKeyTriggered;
    std::function<void()> onResetMetricsClicked;
    std::function<void()> onClearRollClicked;
    // Fired on single-click (non-drag) inside the piano roll:
    // if a pinned take is active, targetSec is exact timestamp in take [0..duration];
    // otherwise if a song is active, targetSec is exact timestamp in song [0..duration].
    std::function<void(double targetSec, bool isPinnedTake)> onTimelineClickPlay;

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
        double songTimeSec = -1.0; // Synced backing track timestamp when sung along to a song
        double midiNote = 0.0;
        double centsError = 0.0;
        float peakAmp = 0.0f;
        bool voiced = false;
        bool hasTarget = false;
        bool recorded = false;
    };

    static constexpr int kPianoWidth = 66;
    static constexpr int kScrollBarSize = 12;
    static constexpr int kWaveformLaneHeight = 46;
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
    double pinnedTakeDurationSec = 0.0;
    double pinnedTakeCursorSec = 0.0;
    double pinnedTakeTimeOffsetSec = 0.0; // Backing track start offset for ruler display
    bool takeAutoFollow = true;           // False while user manually scrolled horizontally
    std::vector<RecordedPitchPoint> ghostTakeTrace;
    bool takePlaying = false;
    double takePlaybackPosSec = 0.0;
    bool isRecordingNow = false;

    double latestNowSec = 0.0;

    std::deque<TracePoint> trace;

    // 2D Viewport (vertical pitch + horizontal time)
    double centerMidi = 57.0;
    double visibleSemitones = 28.0;
    double viewTimeOffsetSec = 0.0;   // Live mode: 0.0 = live follow; < 0 = past; > 0 = future
    double takeViewLeftSec = 0.0;     // Pinned-take mode: absolute seconds at left edge of graph
    double visibleSeconds = 8.4;      // Horizontal zoom span in seconds
    double manualScrollHoldSec = 0.0;

    // Direct drag-panning vs click-to-seek state
    bool isPanning = false;
    bool didDragPan = false;
    juce::Point<float> panStartMouse;
    double panStartCenterMidi = 57.0;
    double panStartTimeOffset = 0.0;
    double panStartTakeLeftSec = 0.0;

    // Interactive piano preview tracking
    int pressedPianoMidi = -1;

    // Scrollbars & floating overlay buttons
    juce::ScrollBar vScroll { true };
    juce::ScrollBar hScroll { false };
    juce::TextButton followLiveBtn;
    juce::TextButton clearRollBtn;
    juce::TextButton resetMetricsBtn;
    bool updatingScrollBars = false;
    bool scrollBarsInitialized = false;
    double lastVStart = -1.0;
    double lastVSize = -1.0;
    double lastHMin = 0.0;
    double lastHMax = 0.0;
    double lastHStart = -1.0;
    double lastHSize = -1.0;

    void scrollBarMoved(juce::ScrollBar* bar, double newRangeStart) override;
    void clampViewport() noexcept;
    void syncScrollBars();

    juce::Rectangle<float> getPianoArea() const noexcept;
    juce::Rectangle<float> getGraphArea() const noexcept;

    float midiToY(double midi, juce::Rectangle<float> graphArea) const noexcept;
    int yToMidi(float y, juce::Rectangle<float> graphArea) const noexcept;
    float relSecToX(double relSec, juce::Rectangle<float> graphArea) const noexcept;
    float takeSecToX(double absSec, juce::Rectangle<float> graphArea) const noexcept;
    double xToTakeSec(float x, juce::Rectangle<float> graphArea) const noexcept;

    static bool isBlackKey(int midi) noexcept;
    bool isMidiInHighlightScale(int midi) const noexcept;
    static juce::Colour colorForCentsError(double absCents, bool hasTarget) noexcept;

    void drawPianoStrip(juce::Graphics& g, juce::Rectangle<float> pianoArea) const;
    void drawGridAndMarkers(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawWaveformLane(juce::Graphics& g, juce::Rectangle<float> waveArea) const;
    void drawTargets(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawTakeOverlays(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawPitchTrace(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawExerciseBanner(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawMetricsPill(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
};

} // namespace vt
