#include "PitchGraphComponent.h"
#include "Theme.h"
#include "../model/Localization.h"
#include <algorithm>
#include <cmath>

namespace vt
{

PitchGraphComponent::PitchGraphComponent()
{
    setOpaque(true);

    vScroll.addListener(this);
    hScroll.addListener(this);
    vScroll.setAutoHide(false);
    hScroll.setAutoHide(false);
    addAndMakeVisible(vScroll);
    addAndMakeVisible(hScroll);

    followLiveBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    followLiveBtn.onClick = [this] { resetToLiveView(); };
    addChildComponent(followLiveBtn);

    clearRollBtn.setColour(juce::TextButton::buttonColourId, theme::bgElevated);
    clearRollBtn.onClick = [this]
    {
        clearAll();
        if (onClearRollClicked)
            onClearRollClicked();
    };
    addAndMakeVisible(clearRollBtn);

    resetMetricsBtn.setColour(juce::TextButton::buttonColourId, theme::bgElevated);
    resetMetricsBtn.onClick = [this]
    {
        if (onResetMetricsClicked)
            onResetMetricsClicked();
    };
    addAndMakeVisible(resetMetricsBtn);

    refreshLanguage();
    clampViewport();
    syncScrollBars();
}

PitchGraphComponent::~PitchGraphComponent()
{
    vScroll.removeListener(this);
    hScroll.removeListener(this);
}

void PitchGraphComponent::refreshLanguage()
{
    followLiveBtn.setButtonText(tr("graph.followLive"));
    clearRollBtn.setButtonText(tr("graph.clearRoll"));
    resetMetricsBtn.setButtonText(tr("metrics.reset"));
    repaint();
}

void PitchGraphComponent::setMetrics(const VocalMetricsSnapshot& metrics)
{
    latestMetrics = metrics;
}

void PitchGraphComponent::setSongModeStatus(bool active, const BackingTrackSnapshot& songSnap)
{
    songModeActive = active;
    latestSongSnap = songSnap;
}

void PitchGraphComponent::setScaleHighlight(int rootPitchClass, bool isMinor)
{
    scaleRootPitchClass = rootPitchClass;
    scaleIsMinor = isMinor;
    repaint();
}

void PitchGraphComponent::setPinnedTake(const juce::String& takeTitle,
                                        const std::vector<RecordedPitchPoint>& points,
                                        double songStartOffsetSec,
                                        double knownDurationSec)
{
    pinnedTakeTitle = takeTitle;
    playbackTakeTrace = points;
    const double ptsDur = points.empty() ? 0.0 : points.back().timeSec;
    pinnedTakeDurationSec = std::max(0.25, std::max(ptsDur, knownDurationSec));
    pinnedTakeTimeOffsetSec = std::max(0.0, songStartOffsetSec);
    pinnedTakeCursorSec = 0.0;
    takeViewLeftSec = 0.0;
    takeAutoFollow = true;
    trace.clear();
    viewTimeOffsetSec = 0.0;
    scrollBarsInitialized = false;
    clampViewport();
    syncScrollBars();
    repaint();
}

void PitchGraphComponent::clearPinnedTake()
{
    pinnedTakeTitle.clear();
    playbackTakeTrace.clear();
    pinnedTakeDurationSec = 0.0;
    pinnedTakeCursorSec = 0.0;
    pinnedTakeTimeOffsetSec = 0.0;
    takeViewLeftSec = 0.0;
    takeAutoFollow = true;
    takePlaying = false;
    takePlaybackPosSec = 0.0;
    scrollBarsInitialized = false;
    syncScrollBars();
    repaint();
}

void PitchGraphComponent::setTakeOverlay(const std::vector<RecordedPitchPoint>& points, bool isGhost)
{
    if (isGhost)
        ghostTakeTrace = points;
    else
        playbackTakeTrace = points;
    repaint();
}

void PitchGraphComponent::clearAll()
{
    trace.clear();
    pinnedTakeTitle.clear();
    playbackTakeTrace.clear();
    pinnedTakeDurationSec = 0.0;
    pinnedTakeCursorSec = 0.0;
    pinnedTakeTimeOffsetSec = 0.0;
    takeViewLeftSec = 0.0;
    takeAutoFollow = true;
    takePlaying = false;
    takePlaybackPosSec = 0.0;
    ghostTakeTrace.clear();
    viewTimeOffsetSec = 0.0;
    scrollBarsInitialized = false;
    syncScrollBars();
    repaint();
}

void PitchGraphComponent::updateTakePlaybackPosition(bool playing, double posSec)
{
    takePlaying = playing;
    takePlaybackPosSec = posSec;
    if (playing && !playbackTakeTrace.empty())
    {
        pinnedTakeCursorSec = posSec;
        // Only auto-page when auto-follow is active AND user is not actively dragging or scrolling!
        if (takeAutoFollow && !isPanning && !hScroll.isMouseButtonDown() && !vScroll.isMouseButtonDown())
        {
            const double prevLeft = takeViewLeftSec;
            if (posSec > takeViewLeftSec + visibleSeconds * 0.88)
                takeViewLeftSec = posSec - visibleSeconds * 0.15;
            else if (posSec < takeViewLeftSec)
                takeViewLeftSec = std::max(0.0, posSec - visibleSeconds * 0.10);

            if (std::abs(takeViewLeftSec - prevLeft) > 1e-4)
            {
                clampViewport();
                syncScrollBars();
            }
        }
    }
}

void PitchGraphComponent::seekPinnedTakeView(double takeSec, bool recenterViewport)
{
    if (playbackTakeTrace.empty())
        return;

    const double clamped = std::clamp(takeSec, 0.0, std::max(0.0, pinnedTakeDurationSec));
    pinnedTakeCursorSec = clamped;
    takePlaybackPosSec = clamped;

    if (recenterViewport)
    {
        takeAutoFollow = true;
        if (clamped < takeViewLeftSec + visibleSeconds * 0.10
            || clamped > takeViewLeftSec + visibleSeconds * 0.85)
        {
            takeViewLeftSec = std::max(0.0, clamped - visibleSeconds * 0.30);
        }
        clampViewport();
        syncScrollBars();
    }
    repaint();
}

void PitchGraphComponent::scrollLiveTraceToSongTime(double songSec)
{
    if (!playbackTakeTrace.empty() || trace.empty())
        return;

    double bestGraphSec = -1.0;
    double bestDist = 1e9;
    for (const auto& pt : trace)
    {
        if (pt.songTimeSec >= 0.0)
        {
            const double d = std::abs(pt.songTimeSec - songSec);
            if (d < bestDist)
            {
                bestDist = d;
                bestGraphSec = pt.timeSec;
            }
        }
    }

    if (bestGraphSec >= 0.0 && bestDist <= 3.0)
    {
        viewTimeOffsetSec = bestGraphSec - latestNowSec;
        clampViewport();
        syncScrollBars();
        repaint();
    }
}

void PitchGraphComponent::setUserProfile(const UserProfile& profile)
{
    userProfile = profile;
    const double mid = 0.5 * static_cast<double>(profile.lowMidiNote + profile.highMidiNote);
    const double span = std::max(18.0, static_cast<double>(profile.highMidiNote - profile.lowMidiNote) + 6.0);
    centerMidi = mid;
    visibleSemitones = std::clamp(span, 18.0, 42.0);
    clampViewport();
    syncScrollBars();
    repaint();
}

void PitchGraphComponent::clearTrace()
{
    trace.clear();
    viewTimeOffsetSec = 0.0;
    syncScrollBars();
    repaint();
}

void PitchGraphComponent::resetToLiveView()
{
    if (!playbackTakeTrace.empty())
    {
        takeAutoFollow = true;
        const double cursor = takePlaying ? takePlaybackPosSec : pinnedTakeCursorSec;
        takeViewLeftSec = std::max(0.0, cursor - visibleSeconds * 0.25);
        manualScrollHoldSec = 0.0;
    }
    else
    {
        viewTimeOffsetSec = 0.0;
        manualScrollHoldSec = 0.0;
    }
    clampViewport();
    syncScrollBars();
    repaint();
}

std::pair<double, double> PitchGraphComponent::getRequiredSnapshotWindow() const noexcept
{
    const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
    const double rightRel = leftRel + visibleSeconds;
    const double pastSec = std::max(5.0, -leftRel + 2.0);
    const double futureSec = std::max(5.0, rightRel + 2.0);
    return { pastSec, futureSec };
}

void PitchGraphComponent::clampViewport() noexcept
{
    visibleSemitones = std::clamp(visibleSemitones, 12.0, 54.0);
    const double halfV = visibleSemitones * 0.5;
    centerMidi = std::clamp(centerMidi, kMinMidi + halfV, kMaxMidi - halfV);

    visibleSeconds = std::clamp(visibleSeconds, 3.5, 24.0);
    if (!playbackTakeTrace.empty())
    {
        const double maxLeft = std::max(0.0, pinnedTakeDurationSec - visibleSeconds * 0.25);
        takeViewLeftSec = std::clamp(takeViewLeftSec, 0.0, maxLeft);
    }
    else
    {
        const double minOffset = -kMaxPastHistorySec + visibleSeconds * kPlayheadAnchorFrac;
        const double maxOffset = kMaxFuturePreviewSec - visibleSeconds * (1.0 - kPlayheadAnchorFrac);
        viewTimeOffsetSec = std::clamp(viewTimeOffsetSec, minOffset, maxOffset);
    }
}

void PitchGraphComponent::syncScrollBars()
{
    updatingScrollBars = true;

    const double vTotal = kMaxMidi - kMinMidi;
    const double vStart = kMaxMidi - (centerMidi + visibleSemitones * 0.5);
    if (!vScroll.isMouseButtonDown()
        && (!scrollBarsInitialized || std::abs(vStart - lastVStart) > 1e-4 || std::abs(visibleSemitones - lastVSize) > 1e-4))
    {
        vScroll.setRangeLimits(0.0, vTotal, juce::dontSendNotification);
        vScroll.setCurrentRange(vStart, visibleSemitones, juce::dontSendNotification);
        lastVStart = vStart;
        lastVSize = visibleSemitones;
    }

    if (!playbackTakeTrace.empty())
    {
        const double hMin = 0.0;
        const double hMax = std::max(visibleSeconds, pinnedTakeDurationSec + 1.0);
        if (!hScroll.isMouseButtonDown()
            && (!scrollBarsInitialized || std::abs(hMin - lastHMin) > 1e-4 || std::abs(hMax - lastHMax) > 1e-4
                || std::abs(takeViewLeftSec - lastHStart) > 1e-4 || std::abs(visibleSeconds - lastHSize) > 1e-4))
        {
            hScroll.setRangeLimits(hMin, hMax, juce::dontSendNotification);
            hScroll.setCurrentRange(takeViewLeftSec, visibleSeconds, juce::dontSendNotification);
            lastHMin = hMin;
            lastHMax = hMax;
            lastHStart = takeViewLeftSec;
            lastHSize = visibleSeconds;
        }
        followLiveBtn.setVisible(!takeAutoFollow);
    }
    else
    {
        const double hMin = -kMaxPastHistorySec;
        const double hMax = kMaxFuturePreviewSec;
        const double hStart = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
        if (!hScroll.isMouseButtonDown()
            && (!scrollBarsInitialized || std::abs(hMin - lastHMin) > 1e-4 || std::abs(hMax - lastHMax) > 1e-4
                || std::abs(hStart - lastHStart) > 1e-4 || std::abs(visibleSeconds - lastHSize) > 1e-4))
        {
            hScroll.setRangeLimits(hMin, hMax, juce::dontSendNotification);
            hScroll.setCurrentRange(hStart, visibleSeconds, juce::dontSendNotification);
            lastHMin = hMin;
            lastHMax = hMax;
            lastHStart = hStart;
            lastHSize = visibleSeconds;
        }
        followLiveBtn.setVisible(std::abs(viewTimeOffsetSec) > 0.15);
    }

    scrollBarsInitialized = true;
    updatingScrollBars = false;
}

void PitchGraphComponent::scrollBarMoved(juce::ScrollBar* bar, double newRangeStart)
{
    if (updatingScrollBars)
        return;

    if (bar == &vScroll)
    {
        centerMidi = (kMaxMidi - newRangeStart) - visibleSemitones * 0.5;
        manualScrollHoldSec = 8.0;
        lastVStart = newRangeStart;
    }
    else if (bar == &hScroll)
    {
        if (!playbackTakeTrace.empty())
        {
            takeViewLeftSec = newRangeStart;
            takeAutoFollow = false;
            lastHStart = newRangeStart;
        }
        else
        {
            viewTimeOffsetSec = newRangeStart + visibleSeconds * kPlayheadAnchorFrac;
            if (std::abs(viewTimeOffsetSec) < 0.12)
                viewTimeOffsetSec = 0.0;
            lastHStart = newRangeStart;
        }
    }

    clampViewport();
    followLiveBtn.setVisible(playbackTakeTrace.empty() ? (std::abs(viewTimeOffsetSec) > 0.15) : !takeAutoFollow);
    repaint();
}

void PitchGraphComponent::pushFrame(double graphTimeSec,
                                    const PitchResult& pitch,
                                    const SchedulerSnapshot& sched,
                                    float inputPeakAmp,
                                    bool recordingActive,
                                    bool timelineAdvancing)
{
    latestPitch = pitch;
    latestSched = sched;
    isRecordingNow = recordingActive;

    // Only advance the live trace timeline when playing, recording, or actively singing
    // (stops the piano roll from drifting away forever when stopped/idle!)
    if (timelineAdvancing && playbackTakeTrace.empty())
    {
        latestNowSec = graphTimeSec;

        TracePoint pt;
        pt.timeSec = graphTimeSec;
        pt.songTimeSec = (songModeActive && latestSongSnap.loaded) ? latestSongSnap.positionSeconds : -1.0;
        pt.voiced = pitch.voiced;
        pt.midiNote = pitch.midiNote;
        pt.peakAmp = std::clamp(inputPeakAmp, 0.0f, 1.0f);
        pt.hasTarget = sched.hasActiveTarget;
        pt.recorded = recordingActive;
        if (pitch.voiced)
        {
            pt.centsError = sched.hasActiveTarget
                                ? (pitch.midiNote - sched.activeTargetMidi) * 100.0
                                : pitch.centsOff;
        }

        trace.push_back(pt);

        const double cutoff = graphTimeSec - (kMaxPastHistorySec + 2.0);
        while (!trace.empty() && trace.front().timeSec < cutoff)
            trace.pop_front();
    }

    // Gently track active exercise key center unless user manually scrolled/panned
    if (manualScrollHoldSec > 0.0)
    {
        manualScrollHoldSec = std::max(0.0, manualScrollHoldSec - (1.0 / 60.0));
    }
    else if (!isPanning && std::abs(viewTimeOffsetSec) < 0.15
             && sched.playing && sched.mode != PracticeMode::FreeSing && sched.currentRootMidi > 0)
    {
        const double desiredCenter = static_cast<double>(sched.currentRootMidi) + 4.5;
        centerMidi = centerMidi * 0.94 + desiredCenter * 0.06;
        clampViewport();
        syncScrollBars();
    }

    repaint();
}

juce::Rectangle<float> PitchGraphComponent::getPianoArea() const noexcept
{
    return juce::Rectangle<float>(0.0f, 0.0f,
                                  static_cast<float>(kPianoWidth),
                                  static_cast<float>(std::max(1, getHeight() - kScrollBarSize - kWaveformLaneHeight)));
}

juce::Rectangle<float> PitchGraphComponent::getGraphArea() const noexcept
{
    return juce::Rectangle<float>(static_cast<float>(kPianoWidth),
                                  0.0f,
                                  static_cast<float>(std::max(1, getWidth() - kPianoWidth - kScrollBarSize)),
                                  static_cast<float>(std::max(1, getHeight() - kScrollBarSize - kWaveformLaneHeight)));
}

void PitchGraphComponent::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int graphW = std::max(1, w - kPianoWidth - kScrollBarSize);
    const int graphH = std::max(1, h - kScrollBarSize - kWaveformLaneHeight);

    vScroll.setBounds(w - kScrollBarSize, 0, kScrollBarSize, graphH);
    hScroll.setBounds(kPianoWidth, h - kScrollBarSize, graphW, kScrollBarSize);

    followLiveBtn.setBounds(kPianoWidth + graphW - 128, graphH - 36, 116, 26);
    resetMetricsBtn.setBounds(kPianoWidth + graphW - 60, 14, 48, 22);
    clearRollBtn.setBounds(kPianoWidth + graphW - 134, 14, 70, 22);
    syncScrollBars();
}

bool PitchGraphComponent::isBlackKey(int midi) noexcept
{
    const int pc = ((midi % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

bool PitchGraphComponent::isMidiInHighlightScale(int midi) const noexcept
{
    if (scaleRootPitchClass < 0)
        return false;
    const int deg = ((midi - scaleRootPitchClass) % 12 + 12) % 12;
    if (scaleIsMinor)
        return deg == 0 || deg == 2 || deg == 3 || deg == 5 || deg == 7 || deg == 8 || deg == 10;
    return deg == 0 || deg == 2 || deg == 4 || deg == 5 || deg == 7 || deg == 9 || deg == 11;
}

juce::Colour PitchGraphComponent::colorForCentsError(double absCents, bool hasTarget) noexcept
{
    if (absCents <= 15.0)
        return theme::pitchGood;
    if (!hasTarget)
        return theme::accentCyan;
    if (absCents <= 35.0)
        return theme::pitchWarn;
    return theme::pitchOff;
}

float PitchGraphComponent::midiToY(double midi, juce::Rectangle<float> graphArea) const noexcept
{
    const double topMidi = centerMidi + visibleSemitones * 0.5;
    const double norm = (topMidi - midi) / visibleSemitones;
    return graphArea.getY() + static_cast<float>(norm) * graphArea.getHeight();
}

int PitchGraphComponent::yToMidi(float y, juce::Rectangle<float> graphArea) const noexcept
{
    const double topMidi = centerMidi + visibleSemitones * 0.5;
    const double norm = static_cast<double>(y - graphArea.getY()) / std::max(1.0, static_cast<double>(graphArea.getHeight()));
    return std::clamp(static_cast<int>(std::round(topMidi - norm * visibleSemitones)),
                      static_cast<int>(kMinMidi), static_cast<int>(kMaxMidi));
}

float PitchGraphComponent::relSecToX(double relSec, juce::Rectangle<float> graphArea) const noexcept
{
    const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
    const double norm = (relSec - leftRel) / visibleSeconds;
    return graphArea.getX() + static_cast<float>(norm) * graphArea.getWidth();
}

float PitchGraphComponent::takeSecToX(double absSec, juce::Rectangle<float> graphArea) const noexcept
{
    const double norm = (absSec - takeViewLeftSec) / visibleSeconds;
    return graphArea.getX() + static_cast<float>(norm) * graphArea.getWidth();
}

double PitchGraphComponent::xToTakeSec(float x, juce::Rectangle<float> graphArea) const noexcept
{
    const double norm = static_cast<double>(x - graphArea.getX()) / std::max(1.0, static_cast<double>(graphArea.getWidth()));
    return takeViewLeftSec + norm * visibleSeconds;
}

void PitchGraphComponent::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgDeep);

    const auto pianoArea = getPianoArea();
    const auto graphArea = getGraphArea();
    const auto waveArea = juce::Rectangle<float>(graphArea.getX(),
                                                 graphArea.getBottom(),
                                                 graphArea.getWidth(),
                                                 static_cast<float>(kWaveformLaneHeight));

    {
        juce::Graphics::ScopedSaveState clipState(g);
        g.reduceClipRegion(graphArea.toNearestInt());
        drawGridAndMarkers(g, graphArea);
        drawTargets(g, graphArea);
        drawTakeOverlays(g, graphArea);
        drawPitchTrace(g, graphArea);
        drawExerciseBanner(g, graphArea);
        drawMetricsPill(g, graphArea);
    }

    {
        juce::Graphics::ScopedSaveState clipWave(g);
        g.reduceClipRegion(waveArea.toNearestInt());
        drawWaveformLane(g, waveArea);
    }

    drawPianoStrip(g, pianoArea);

    // Left waveform label strip beneath piano
    auto waveLabelRect = juce::Rectangle<float>(0.0f, waveArea.getY(), static_cast<float>(kPianoWidth), waveArea.getHeight());
    g.setColour(theme::bgPanel);
    g.fillRect(waveLabelRect);
    g.setColour(theme::borderSubtle);
    g.drawHorizontalLine(static_cast<int>(waveLabelRect.getY()), 0.0f, static_cast<float>(getWidth()));
    g.drawVerticalLine(kPianoWidth - 1, waveLabelRect.getY(), waveLabelRect.getBottom());

    g.setColour(isRecordingNow ? theme::pitchOff : theme::textSecondary);
    g.setFont(theme::makeFont(9.5f, true));
    g.drawText(isRecordingNow ? "REC WAV" : "WAVE", waveLabelRect.toNearestInt(), juce::Justification::centred);

    // Subtle corner fills around scrollbars
    g.setColour(theme::bgPanel);
    g.fillRect(0, getHeight() - kScrollBarSize, kPianoWidth, kScrollBarSize);
    g.fillRect(getWidth() - kScrollBarSize, static_cast<int>(waveArea.getY()), kScrollBarSize, kWaveformLaneHeight + kScrollBarSize);
}

void PitchGraphComponent::drawWaveformLane(juce::Graphics& g, juce::Rectangle<float> waveArea) const
{
    // Reaper-style dark audio item lane
    g.setColour(isRecordingNow ? juce::Colour(0xff1c1118) : juce::Colour(0xff0d121d));
    g.fillRect(waveArea);

    const float cy = waveArea.getCentreY();
    const float maxHalfH = (waveArea.getHeight() * 0.44f);

    // Subtle center zero line & -12dB lines
    g.setColour(theme::borderSubtle.withAlpha(0.55f));
    g.drawHorizontalLine(static_cast<int>(std::round(cy)), waveArea.getX(), waveArea.getRight());
    g.setColour(theme::borderSubtle.withAlpha(0.22f));
    g.drawHorizontalLine(static_cast<int>(std::round(cy - maxHalfH * 0.5f)), waveArea.getX(), waveArea.getRight());
    g.drawHorizontalLine(static_cast<int>(std::round(cy + maxHalfH * 0.5f)), waveArea.getX(), waveArea.getRight());

    const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
    const double rightRel = leftRel + visibleSeconds;
    const float barW = std::max(1.8f, static_cast<float>(waveArea.getWidth() / std::max(1.0, visibleSeconds * 55.0)));

    auto drawBar = [&](double relSec, float peakAmp, juce::Colour col)
    {
        if (relSec < leftRel - 0.1 || relSec > rightRel + 0.1)
            return;
        const float x = relSecToX(relSec, waveArea);
        // Mild visual boost so normal vocal levels look full and clear like Reaper peaks
        const float scaled = std::clamp(std::sqrt(std::max(0.0f, peakAmp)) * 1.12f, 0.0f, 1.0f);
        const float h = std::max(1.2f, scaled * maxHalfH);
        g.setColour(col.withAlpha(0.45f));
        g.fillRect(x - barW * 0.5f, cy - h, barW, h * 2.0f);
        g.setColour(col.withAlpha(0.92f));
        g.fillRect(x - barW * 0.5f, cy - h * 0.65f, barW, h * 1.3f);
    };

    if (!playbackTakeTrace.empty())
    {
        for (const auto& pt : playbackTakeTrace)
        {
            if (pt.timeSec < takeViewLeftSec - 0.1 || pt.timeSec > takeViewLeftSec + visibleSeconds + 0.1)
                continue;
            const float x = takeSecToX(pt.timeSec, waveArea);
            const float amp = (pt.peakAmp > 0.001f) ? pt.peakAmp : (pt.voiced ? 0.22f : 0.01f);
            const float scaled = std::clamp(std::sqrt(std::max(0.0f, amp)) * 1.12f, 0.0f, 1.0f);
            const float h = std::max(1.2f, scaled * maxHalfH);
            g.setColour(theme::accentCyan.withAlpha(0.45f));
            g.fillRect(x - barW * 0.5f, cy - h, barW, h * 2.0f);
            g.setColour(theme::accentCyan.withAlpha(0.92f));
            g.fillRect(x - barW * 0.5f, cy - h * 0.65f, barW, h * 1.3f);
        }

        const float playX = takeSecToX(takePlaying ? takePlaybackPosSec : pinnedTakeCursorSec, waveArea);
        if (playX >= waveArea.getX() - 2.0f && playX <= waveArea.getRight() + 2.0f)
        {
            g.setColour(takePlaying ? theme::pitchWarn : theme::accentCyan);
            g.drawVerticalLine(static_cast<int>(std::round(playX)), waveArea.getY(), waveArea.getBottom());
        }
        return;
    }

    for (const auto& pt : trace)
    {
        const auto col = pt.recorded ? theme::pitchOff : (pt.voiced ? theme::pitchGood : theme::accentCyan.withAlpha(0.55f));
        drawBar(pt.timeSec - latestNowSec, pt.peakAmp, col);
    }

    // Playhead vertical line continues through waveform lane
    const float nowX = relSecToX(0.0, waveArea);
    if (nowX >= waveArea.getX() - 2.0f && nowX <= waveArea.getRight() + 2.0f)
    {
        g.setColour(isRecordingNow ? theme::pitchOff : theme::accentCyan);
        g.drawVerticalLine(static_cast<int>(std::round(nowX)), waveArea.getY(), waveArea.getBottom());
    }
}

void PitchGraphComponent::drawGridAndMarkers(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    const int minMidi = std::max(static_cast<int>(kMinMidi), static_cast<int>(std::floor(centerMidi - visibleSemitones * 0.5)) - 1);
    const int maxMidi = std::min(static_cast<int>(kMaxMidi), static_cast<int>(std::ceil(centerMidi + visibleSemitones * 0.5)) + 1);
    const float rowH = graphArea.getHeight() / static_cast<float>(visibleSemitones);

    const int userLow = std::min(userProfile.lowMidiNote, userProfile.highMidiNote);
    const int userHigh = std::max(userProfile.lowMidiNote, userProfile.highMidiNote);

    for (int m = minMidi; m <= maxMidi; ++m)
    {
        const float cy = midiToY(static_cast<double>(m), graphArea);
        const float y0 = cy - rowH * 0.5f;
        const bool black = isBlackKey(m);
        const bool inRange = (m >= userLow && m <= userHigh);

        juce::Colour rowCol = black ? juce::Colour(0xff0b0e15) : juce::Colour(0xff101522);
        if (isMidiInHighlightScale(m))
        {
            const bool isTonic = (((m - scaleRootPitchClass) % 12 + 12) % 12) == 0;
            rowCol = rowCol.interpolatedWith(isTonic ? theme::accentCyan : theme::pitchGood, isTonic ? 0.16f : 0.08f);
        }
        if (!inRange)
            rowCol = rowCol.darker(0.32f);

        g.setColour(rowCol);
        g.fillRect(graphArea.getX(), y0, graphArea.getWidth(), rowH);

        const bool isC = ((m % 12) == 0);
        g.setColour(isC ? theme::borderBright.withAlpha(0.50f) : theme::borderSubtle.withAlpha(0.22f));
        g.drawHorizontalLine(static_cast<int>(std::round(y0 + rowH)), graphArea.getX(), graphArea.getRight());
    }

    const bool hasPinned = !playbackTakeTrace.empty();
    const int tickStep = (visibleSeconds > 15.0) ? 2 : 1;

    g.setFont(theme::makeFont(9.5f));
    if (hasPinned)
    {
        const int firstAbs = std::max(0, static_cast<int>(std::floor(takeViewLeftSec / tickStep)) * tickStep);
        const int lastAbs = static_cast<int>(std::ceil((takeViewLeftSec + visibleSeconds) / tickStep)) * tickStep;

        for (int absSec = firstAbs; absSec <= lastAbs; absSec += tickStep)
        {
            const float x = takeSecToX(static_cast<double>(absSec), graphArea);
            if (x < graphArea.getX() || x > graphArea.getRight())
                continue;

            g.setColour(theme::borderSubtle.withAlpha((absSec % 5 == 0) ? 0.38f : 0.20f));
            g.drawVerticalLine(static_cast<int>(std::round(x)), graphArea.getY(), graphArea.getBottom());

            const int displaySec = std::max(0, static_cast<int>(std::round(static_cast<double>(absSec) + pinnedTakeTimeOffsetSec)));
            const int m = displaySec / 60;
            const int s = displaySec % 60;
            const juce::String lbl = juce::String(m) + ":" + juce::String(s).paddedLeft('0', 2);
            g.setColour(theme::textMuted.withAlpha(0.85f));
            g.drawText(lbl, static_cast<int>(x) - 18, static_cast<int>(graphArea.getBottom()) - 15, 36, 13,
                       juce::Justification::centred);
        }
    }
    else
    {
        const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
        const double rightRel = leftRel + visibleSeconds;
        const int firstSec = static_cast<int>(std::floor(leftRel / tickStep)) * tickStep;
        const int lastSec = static_cast<int>(std::ceil(rightRel / tickStep)) * tickStep;

        for (int sec = firstSec; sec <= lastSec; sec += tickStep)
        {
            if (sec == 0) continue;
            const float x = relSecToX(static_cast<double>(sec), graphArea);
            if (x < graphArea.getX() || x > graphArea.getRight())
                continue;

            g.setColour(theme::borderSubtle.withAlpha((sec % 5 == 0) ? 0.38f : 0.20f));
            g.drawVerticalLine(static_cast<int>(std::round(x)), graphArea.getY(), graphArea.getBottom());

            const juce::String lbl = (sec > 0 ? "+" : "") + juce::String(sec) + "s";
            g.setColour(theme::textMuted.withAlpha(0.75f));
            g.drawText(lbl, static_cast<int>(x) - 18, static_cast<int>(graphArea.getBottom()) - 15, 36, 13,
                       juce::Justification::centred);
        }
    }

    // Vocal range & passaggio boundary lines
    auto drawMarkerLine = [&](int midi, juce::Colour col, const juce::String& label, bool dashed)
    {
        const float y = midiToY(static_cast<double>(midi), graphArea);
        if (y < graphArea.getY() - 10.0f || y > graphArea.getBottom() + 10.0f)
            return;

        g.setColour(col.withAlpha(0.55f));
        if (dashed)
        {
            const float dashes[2] = { 6.0f, 5.0f };
            g.drawDashedLine(juce::Line<float>(graphArea.getX(), y, graphArea.getRight(), y),
                             dashes, 2, 1.25f);
        }
        else
        {
            g.drawHorizontalLine(static_cast<int>(std::round(y)), graphArea.getX(), graphArea.getRight());
        }

        auto tagRect = juce::Rectangle<float>(graphArea.getRight() - 92.0f, y - 16.0f, 86.0f, 15.0f);
        g.setColour(theme::bgDeep.withAlpha(0.82f));
        g.fillRoundedRectangle(tagRect, 3.0f);
        g.setColour(col.withAlpha(0.95f));
        g.setFont(theme::makeFont(10.0f, true));
        g.drawText(label, tagRect.toNearestInt(), juce::Justification::centred);
    };

    drawMarkerLine(userLow, theme::accentCyan.withAlpha(0.55f), tr("graph.low") + u8(" · ") + midiToNoteName(userLow), false);
    drawMarkerLine(userHigh, theme::accentCyan.withAlpha(0.55f), tr("graph.high") + u8(" · ") + midiToNoteName(userHigh), false);

    if (userProfile.passaggio1Midi > userLow && userProfile.passaggio1Midi < userHigh)
        drawMarkerLine(userProfile.passaggio1Midi, theme::passaggioLine, "P1" + u8(" · ") + midiToNoteName(userProfile.passaggio1Midi), true);

    if (userProfile.passaggio2Midi > userLow && userProfile.passaggio2Midi < userHigh)
        drawMarkerLine(userProfile.passaggio2Midi, theme::passaggioLine, "P2" + u8(" · ") + midiToNoteName(userProfile.passaggio2Midi), true);

    // Playhead vertical line (pinned take uses absolute take cursor; live mode uses relSec = 0)
    const float nowX = hasPinned
                           ? takeSecToX(takePlaying ? takePlaybackPosSec : pinnedTakeCursorSec, graphArea)
                           : relSecToX(0.0, graphArea);
    if (nowX >= graphArea.getX() - 4.0f && nowX <= graphArea.getRight() + 4.0f)
    {
        const auto headCol = hasPinned ? (takePlaying ? theme::pitchWarn : theme::accentCyan) : theme::accentCyan;
        g.setColour(headCol.withAlpha(0.14f));
        g.fillRect(nowX - 2.0f, graphArea.getY(), 4.0f, graphArea.getHeight());
        g.setColour(headCol.withAlpha(0.85f));
        g.drawVerticalLine(static_cast<int>(std::round(nowX)), graphArea.getY(), graphArea.getBottom());

        auto nowPill = juce::Rectangle<float>(nowX - 24.0f, graphArea.getBottom() - 17.0f, 48.0f, 15.0f);
        g.setColour(headCol.withAlpha(0.24f));
        g.fillRoundedRectangle(nowPill, 3.0f);
        g.setColour(headCol);
        g.setFont(theme::makeFont(9.5f, true));
        if (hasPinned)
        {
            const int curS = std::max(0, static_cast<int>(std::floor((takePlaying ? takePlaybackPosSec : pinnedTakeCursorSec) + pinnedTakeTimeOffsetSec)));
            g.drawText(juce::String(curS / 60) + ":" + juce::String(curS % 60).paddedLeft('0', 2),
                       nowPill.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            g.drawText(tr("graph.now"), nowPill.toNearestInt(), juce::Justification::centred);
        }
    }
}

void PitchGraphComponent::drawTargets(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    if (latestSched.mode == PracticeMode::FreeSing)
        return;

    const float rowH = graphArea.getHeight() / static_cast<float>(visibleSemitones);

    for (const auto& tv : latestSched.visibleTargets)
    {
        const float x0 = relSecToX(tv.startRelSec, graphArea);
        const float x1 = relSecToX(tv.endRelSec, graphArea);
        if (x1 < graphArea.getX() || x0 > graphArea.getRight())
            continue;

        if (tv.isChordCue)
        {
            const float yRoot = midiToY(tv.startMidi, graphArea);
            const auto rect = juce::Rectangle<float>(x0, yRoot - rowH * 0.55f, std::max(28.0f, x1 - x0), rowH * 1.1f);
            g.setColour(theme::accentIndigo.withAlpha(0.18f));
            g.fillRoundedRectangle(rect, 4.0f);
            g.setColour(theme::accentIndigo.withAlpha(0.55f));
            g.drawRoundedRectangle(rect, 4.0f, 1.0f);

            g.setColour(theme::textPrimary.withAlpha(0.85f));
            g.setFont(theme::makeFont(10.5f, true));
            g.drawText(tr("graph.key") + " " + midiToNoteName(tv.keyRootMidi), rect.toNearestInt(), juce::Justification::centred);
            continue;
        }

        const bool isActiveNow = (tv.startRelSec <= 0.0 && tv.endRelSec >= 0.0);

        if (tv.isGlide && std::abs(tv.endMidi - tv.startMidi) > 0.1)
        {
            const float yStart = midiToY(tv.startMidi, graphArea);
            const float yEnd = midiToY(tv.endMidi, graphArea);

            juce::Path ribbon;
            const float halfH = rowH * 0.36f;
            ribbon.startNewSubPath(x0, yStart - halfH);
            ribbon.lineTo(x1, yEnd - halfH);
            ribbon.lineTo(x1, yEnd + halfH);
            ribbon.lineTo(x0, yStart + halfH);
            ribbon.closeSubPath();

            g.setColour((isActiveNow ? theme::accentCyan : theme::accentIndigo).withAlpha(isActiveNow ? 0.32f : 0.20f));
            g.fillPath(ribbon);

            g.setColour((isActiveNow ? theme::accentCyan : theme::accentIndigo).withAlpha(0.85f));
            g.drawLine(x0, yStart, x1, yEnd, 2.0f);
        }
        else
        {
            const float cy = midiToY(tv.endMidi, graphArea);
            const float barH = std::max(10.0f, rowH * 0.72f);
            const auto rect = juce::Rectangle<float>(x0, cy - barH * 0.5f, std::max(6.0f, x1 - x0), barH);

            g.setColour((isActiveNow ? theme::accentCyan : theme::accentIndigo).withAlpha(isActiveNow ? 0.30f : 0.20f));
            g.fillRoundedRectangle(rect, 4.0f);

            const float sweetH = std::max(3.0f, rowH * 0.30f);
            g.setColour(theme::pitchGood.withAlpha(isActiveNow ? 0.28f : 0.14f));
            g.fillRect(rect.getX() + 1.0f, cy - sweetH * 0.5f, std::max(0.0f, rect.getWidth() - 2.0f), sweetH);

            g.setColour((isActiveNow ? theme::accentCyan : theme::accentIndigo).withAlpha(0.85f));
            g.drawRoundedRectangle(rect, 4.0f, isActiveNow ? 1.5f : 1.0f);

            if (rect.getWidth() >= 28.0f)
            {
                g.setColour(theme::textPrimary.withAlpha(0.88f));
                g.setFont(theme::makeFont(10.0f, true));
                g.drawText(midiToNoteName(static_cast<int>(std::round(tv.endMidi))),
                           rect.toNearestInt(), juce::Justification::centred);
            }
        }
    }
}

void PitchGraphComponent::drawTakeOverlays(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    const bool hasPinned = !playbackTakeTrace.empty();

    auto drawAbsoluteCurve = [&](const std::vector<RecordedPitchPoint>& pts, bool colorByAccuracy, juce::Colour fixedCol, float thickness)
    {
        if (pts.size() < 2)
            return;
        for (size_t i = 1; i < pts.size(); ++i)
        {
            const auto& p0 = pts[i - 1];
            const auto& p1 = pts[i];
            if (!p0.voiced || !p1.voiced) continue;
            if ((p1.timeSec - p0.timeSec) > 0.22 || std::abs(p1.midiNote - p0.midiNote) > 7.0) continue;
            if (p1.timeSec < takeViewLeftSec - 0.5 || p0.timeSec > takeViewLeftSec + visibleSeconds + 0.5) continue;

            const float x0 = takeSecToX(p0.timeSec, graphArea);
            const float x1 = takeSecToX(p1.timeSec, graphArea);
            const float y0 = midiToY(p0.midiNote, graphArea);
            const float y1 = midiToY(p1.midiNote, graphArea);

            const auto col = colorByAccuracy ? colorForCentsError(std::abs(p1.centsError), false) : fixedCol;
            if (colorByAccuracy)
            {
                g.setColour(col.withAlpha(0.22f));
                g.drawLine(x0, y0, x1, y1, thickness + 3.5f);
            }
            g.setColour(col);
            g.drawLine(x0, y0, x1, y1, thickness);
        }
    };

    if (hasPinned)
    {
        if (!ghostTakeTrace.empty())
            drawAbsoluteCurve(ghostTakeTrace, false, theme::passaggioLine.withAlpha(0.55f), 2.2f);
        drawAbsoluteCurve(playbackTakeTrace, true, theme::pitchWarn, 2.6f);
        return;
    }

    if (!ghostTakeTrace.empty())
    {
        const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
        const double rightRel = leftRel + visibleSeconds;
        const double anchor = latestSongSnap.playing ? latestSongSnap.positionSeconds : ghostTakeTrace.back().timeSec;
        for (size_t i = 1; i < ghostTakeTrace.size(); ++i)
        {
            const auto& p0 = ghostTakeTrace[i - 1];
            const auto& p1 = ghostTakeTrace[i];
            if (!p0.voiced || !p1.voiced) continue;
            if ((p1.timeSec - p0.timeSec) > 0.22 || std::abs(p1.midiNote - p0.midiNote) > 7.0) continue;
            const double rel0 = p0.timeSec - anchor;
            const double rel1 = p1.timeSec - anchor;
            if (rel1 < leftRel - 0.5 || rel0 > rightRel + 0.5) continue;
            g.setColour(theme::passaggioLine.withAlpha(0.55f));
            g.drawLine(relSecToX(rel0, graphArea), midiToY(p0.midiNote, graphArea),
                       relSecToX(rel1, graphArea), midiToY(p1.midiNote, graphArea), 2.2f);
        }
    }
}

void PitchGraphComponent::drawPitchTrace(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    if (trace.size() >= 2)
    {
        const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
        const double rightRel = leftRel + visibleSeconds;

        for (size_t i = 1; i < trace.size(); ++i)
        {
            const auto& p0 = trace[i - 1];
            const auto& p1 = trace[i];
            if (!p0.voiced || !p1.voiced)
                continue;

            const double rel0 = p0.timeSec - latestNowSec;
            const double rel1 = p1.timeSec - latestNowSec;
            if (rel1 < leftRel - 0.5 || rel0 > rightRel + 0.5)
                continue;

            if ((p1.timeSec - p0.timeSec) > 0.18 || std::abs(p1.midiNote - p0.midiNote) > 7.0)
                continue;

            const float x0 = relSecToX(rel0, graphArea);
            const float x1 = relSecToX(rel1, graphArea);
            const float y0 = midiToY(p0.midiNote, graphArea);
            const float y1 = midiToY(p1.midiNote, graphArea);

            const auto col = colorForCentsError(std::abs(p1.centsError), p1.hasTarget);

            g.setColour(col.withAlpha(0.24f));
            g.drawLine(x0, y0, x1, y1, 6.5f);

            g.setColour(col);
            g.drawLine(x0, y0, x1, y1, 2.6f);
        }
    }

    if (latestPitch.voiced && (takePlaying || playbackTakeTrace.empty()))
    {
        const float nowX = !playbackTakeTrace.empty()
                               ? takeSecToX(takePlaying ? takePlaybackPosSec : pinnedTakeCursorSec, graphArea)
                               : relSecToX(0.0, graphArea);
        if (nowX >= graphArea.getX() - 12.0f && nowX <= graphArea.getRight() + 12.0f)
        {
            const float nowY = midiToY(latestPitch.midiNote, graphArea);
            const double err = latestSched.hasActiveTarget
                                   ? std::abs((latestPitch.midiNote - latestSched.activeTargetMidi) * 100.0)
                                   : std::abs(latestPitch.centsOff);
            const auto col = colorForCentsError(err, latestSched.hasActiveTarget);

            g.setColour(col.withAlpha(0.32f));
            g.fillEllipse(nowX - 10.0f, nowY - 10.0f, 20.0f, 20.0f);
            g.setColour(col);
            g.fillEllipse(nowX - 5.0f, nowY - 5.0f, 10.0f, 10.0f);
            g.setColour(juce::Colours::white);
            g.fillEllipse(nowX - 2.2f, nowY - 2.2f, 4.4f, 4.4f);
        }
    }
}

void PitchGraphComponent::drawExerciseBanner(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    if (takePlaying || !playbackTakeTrace.empty())
    {
        if (!songModeActive && latestSched.mode == PracticeMode::FreeSing)
        {
            const float bannerW = std::min(graphArea.getWidth() - 370.0f, 440.0f);
            if (bannerW >= 160.0f)
            {
                auto banner = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f, bannerW, 34.0f);
                g.setColour(theme::bgPanel.withAlpha(0.90f));
                g.fillRoundedRectangle(banner, 8.0f);
                g.setColour(takePlaying ? theme::pitchWarn.withAlpha(0.75f) : theme::accentCyan.withAlpha(0.55f));
                g.drawRoundedRectangle(banner, 8.0f, 1.1f);

                const juce::String label = (takePlaying ? tr("mode.takePlayback") : tr("graph.pinnedTake"))
                                           + u8("  ·  ") + (pinnedTakeTitle.isNotEmpty() ? pinnedTakeTitle : "Take");
                g.setColour(theme::textPrimary);
                g.setFont(theme::makeFont(12.0f, true));
                g.drawText(label, banner.toNearestInt().reduced(10, 0), juce::Justification::centredLeft, true);
                return;
            }
        }
    }

    if (songModeActive)
    {
        const float bannerW = std::min(graphArea.getWidth() - 370.0f, 480.0f);
        if (bannerW < 160.0f) return;

        auto banner = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f, bannerW, 44.0f);
        g.setColour(theme::bgPanel.withAlpha(0.90f));
        g.fillRoundedRectangle(banner, 8.0f);
        g.setColour(latestSongSnap.playing ? theme::accentCyan.withAlpha(0.65f) : theme::borderSubtle);
        g.drawRoundedRectangle(banner, 8.0f, 1.2f);

        auto inner = banner.toNearestInt().reduced(10, 4);
        if (!latestSongSnap.loaded)
        {
            g.setColour(theme::textSecondary);
            g.setFont(theme::makeFont(12.0f));
            g.drawText(tr("song.noSongLoaded"), inner, juce::Justification::centredLeft, true);
            return;
        }

        g.setColour(theme::textPrimary);
        g.setFont(theme::makeFont(13.0f, true));
        g.drawText(latestSongSnap.title, inner.removeFromTop(18), juce::Justification::centredLeft, true);

        juce::String sub = formatDuration(latestSongSnap.positionSeconds) + " / " + formatDuration(latestSongSnap.durationSeconds);
        if (latestSongSnap.loopEnabled)
            sub += u8("  ·  Loop A-B");
        if (std::abs(latestSongSnap.transposeSemitones) >= 0.5f)
            sub += u8("  ·  ") + juce::String(latestSongSnap.transposeSemitones > 0 ? "+" : "") + juce::String(static_cast<int>(latestSongSnap.transposeSemitones)) + " st";
        if (std::abs(latestSongSnap.speedRatio - 1.0) >= 0.02)
            sub += u8("  ·  ") + juce::String(latestSongSnap.speedRatio, 2) + "x";

        g.setColour(theme::accentCyan);
        g.setFont(theme::makeFont(11.0f));
        g.drawText(sub, inner, juce::Justification::centredLeft, true);
        return;
    }

    if (latestSched.mode == PracticeMode::FreeSing)
    {
        auto pill = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f,
                                           std::min(430.0f, graphArea.getWidth() - 28.0f), 32.0f);
        g.setColour(theme::bgPanel.withAlpha(0.84f));
        g.fillRoundedRectangle(pill, 8.0f);
        g.setColour(theme::borderSubtle);
        g.drawRoundedRectangle(pill, 8.0f, 1.0f);

        g.setColour(theme::textSecondary);
        g.setFont(theme::makeFont(12.0f));
        g.drawText(tr("graph.freeBanner"),
                   pill.toNearestInt().reduced(10, 0), juce::Justification::centredLeft, true);
        return;
    }

    const float bannerW = std::min(graphArea.getWidth() - 28.0f, 680.0f);
    auto banner = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f, bannerW, 56.0f);

    g.setColour(theme::bgPanel.withAlpha(0.90f));
    g.fillRoundedRectangle(banner, 10.0f);
    g.setColour(latestSched.playing ? theme::accentCyan.withAlpha(0.55f) : theme::borderSubtle);
    g.drawRoundedRectangle(banner, 10.0f, 1.2f);

    auto inner = banner.toNearestInt().reduced(12, 6);

    auto cueBox = inner.removeFromLeft(162).toFloat();
    g.setColour(theme::accentIndigo.withAlpha(0.28f));
    g.fillRoundedRectangle(cueBox, 6.0f);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(14.5f, true));
    g.drawText(latestSched.syllableCue.isNotEmpty() ? latestSched.syllableCue : tr("graph.sing"),
               cueBox.toNearestInt().reduced(4, 0), juce::Justification::centred);

    inner.removeFromLeft(12);

    auto topLine = inner.removeFromTop(22);
    const juce::String progress = tr("graph.key") + " " + midiToNoteName(latestSched.currentRootMidi)
                                  + " (" + juce::String(latestSched.keyIndex + 1) + "/" + juce::String(std::max(1, latestSched.totalKeys)) + ")"
                                  + (latestSched.totalExercises > 1
                                         ? (u8("  ·  ") + tr("graph.exShort") + " " + juce::String(latestSched.exerciseIndex + 1) + "/" + juce::String(latestSched.totalExercises))
                                         : "");

    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(13.5f, true));
    g.drawText(latestSched.exerciseName, topLine.removeFromLeft(topLine.getWidth() - 185), juce::Justification::centredLeft);

    g.setColour(theme::accentCyan);
    g.setFont(theme::makeFont(12.0f, true));
    g.drawText(progress, topLine, juce::Justification::centredRight);

    g.setColour(latestSched.completed ? theme::pitchGood : theme::textSecondary);
    g.setFont(theme::makeFont(12.0f));
    const juce::String subText = latestSched.completed
                                     ? tr("graph.completed")
                                     : latestSched.techniqueTip;
    g.drawText(subText, inner, juce::Justification::centredLeft, true);
}

void PitchGraphComponent::drawMetricsPill(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    const float pillW = latestMetrics.vibratoActive ? 286.0f : 200.0f;
    auto pill = juce::Rectangle<float>(graphArea.getRight() - pillW - 142.0f, graphArea.getY() + 12.0f, pillW, 26.0f);
    if (pill.getX() < graphArea.getX() + 12.0f)
        return;

    g.setColour(theme::bgPanel.withAlpha(0.88f));
    g.fillRoundedRectangle(pill, 6.0f);
    g.setColour(theme::borderSubtle);
    g.drawRoundedRectangle(pill, 6.0f, 1.0f);

    const juce::String inTuneStr = tr("metrics.inTune") + ": "
                                   + (latestMetrics.voicedFrames > 0 ? (juce::String(static_cast<int>(std::round(latestMetrics.inTunePercent))) + "%") : "--");
    const juce::String biasStr = tr("metrics.bias") + ": "
                                 + (latestMetrics.voicedFrames > 0
                                        ? ((latestMetrics.avgBiasCents >= 0.0 ? "+" : "") + juce::String(static_cast<int>(std::round(latestMetrics.avgBiasCents))) + " ct")
                                        : "--");
    juce::String line = inTuneStr + u8("  ·  ") + biasStr;
    if (latestMetrics.vibratoActive)
    {
        line += u8("  ·  ") + tr("metrics.vib") + ": "
                + juce::String(latestMetrics.vibratoRateHz, 1) + "Hz "
                + u8("±") + juce::String(static_cast<int>(std::round(latestMetrics.vibratoExtentCents))) + "c";
    }

    g.setColour(latestMetrics.vibratoActive ? theme::accentCyan : theme::textPrimary);
    g.setFont(theme::makeFont(10.8f, true));
    g.drawText(line, pill.toNearestInt().reduced(8, 0), juce::Justification::centred, true);
}

void PitchGraphComponent::drawPianoStrip(juce::Graphics& g, juce::Rectangle<float> pianoArea) const
{
    g.setColour(theme::bgPanel);
    g.fillRect(pianoArea);

    const int minMidi = std::max(static_cast<int>(kMinMidi), static_cast<int>(std::floor(centerMidi - visibleSemitones * 0.5)) - 1);
    const int maxMidi = std::min(static_cast<int>(kMaxMidi), static_cast<int>(std::ceil(centerMidi + visibleSemitones * 0.5)) + 1);
    const float rowH = pianoArea.getHeight() / static_cast<float>(visibleSemitones);

    {
        juce::Graphics::ScopedSaveState clipState(g);
        g.reduceClipRegion(pianoArea.toNearestInt());

        for (int m = minMidi; m <= maxMidi; ++m)
        {
            const float cy = midiToY(static_cast<double>(m), pianoArea);
            const float y0 = cy - rowH * 0.5f;
            const bool black = isBlackKey(m);
            const bool isPressed = (m == pressedPianoMidi);
            const bool isSung = (latestPitch.voiced && latestPitch.nearestMidiNote == m);
            const bool isTarget = (latestSched.hasActiveTarget && static_cast<int>(std::round(latestSched.activeTargetMidi)) == m);

            auto keyRect = juce::Rectangle<float>(pianoArea.getX() + 2.0f, y0 + 0.5f,
                                                  pianoArea.getWidth() - 4.0f, std::max(2.0f, rowH - 1.0f));

            juce::Colour fill = black ? juce::Colour(0xff141926) : juce::Colour(0xffcfd8ea);
            if (isPressed)
                fill = theme::accentCyan;
            else if (isSung)
                fill = theme::pitchGood;
            else if (isTarget)
                fill = theme::accentIndigo.brighter(0.25f);

            g.setColour(fill);
            if (black)
                g.fillRoundedRectangle(keyRect.withWidth(keyRect.getWidth() * 0.72f), 2.5f);
            else
                g.fillRoundedRectangle(keyRect, 2.5f);

            const bool isC = ((m % 12) == 0);
            if (isC || isPressed || isSung || (latestSched.mode != PracticeMode::FreeSing && m == latestSched.currentRootMidi))
            {
                g.setColour((black && !isPressed && !isSung && !isTarget) ? theme::textSecondary : juce::Colour(0xff0b0f18));
                g.setFont(theme::makeFont(std::clamp(rowH * 0.58f, 8.5f, 11.5f), isC || isSung));
                g.drawText(midiToNoteName(m), keyRect.toNearestInt().reduced(4, 0), juce::Justification::centredRight);
            }
        }
    }

    g.setColour(theme::borderSubtle);
    g.drawVerticalLine(static_cast<int>(pianoArea.getRight()) - 1, pianoArea.getY(), pianoArea.getBottom());
}

void PitchGraphComponent::mouseMove(const juce::MouseEvent& e)
{
    auto interactiveTimeline = getGraphArea().withBottom(static_cast<float>(getHeight() - kScrollBarSize));
    if (interactiveTimeline.contains(e.position))
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    else if (getPianoArea().contains(e.position))
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    else
        setMouseCursor(juce::MouseCursor::NormalCursor);
}

void PitchGraphComponent::mouseDown(const juce::MouseEvent& e)
{
    const auto pianoArea = getPianoArea();
    const auto interactiveTimeline = getGraphArea().withBottom(static_cast<float>(getHeight() - kScrollBarSize));

    if (pianoArea.contains(e.position))
    {
        const int midi = yToMidi(e.position.y, pianoArea);
        pressedPianoMidi = midi;
        if (onPianoKeyTriggered)
            onPianoKeyTriggered(midi, true);
        repaint();
    }
    else if (interactiveTimeline.contains(e.position))
    {
        isPanning = true;
        didDragPan = false;
        panStartMouse = e.position;
        panStartCenterMidi = centerMidi;
        panStartTimeOffset = viewTimeOffsetSec;
        panStartTakeLeftSec = takeViewLeftSec;
        manualScrollHoldSec = 8.0;
    }
}

void PitchGraphComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (pressedPianoMidi >= 0)
    {
        const auto pianoArea = getPianoArea();
        const int midi = yToMidi(e.position.y, pianoArea);
        if (midi != pressedPianoMidi)
        {
            if (onPianoKeyTriggered)
            {
                onPianoKeyTriggered(pressedPianoMidi, false);
                onPianoKeyTriggered(midi, true);
            }
            pressedPianoMidi = midi;
            repaint();
        }
        return;
    }

    if (isPanning)
    {
        const float dx = e.position.x - panStartMouse.x;
        const float dy = e.position.y - panStartMouse.y;
        if (!didDragPan && std::hypot(dx, dy) < 4.5f)
            return;

        didDragPan = true;
        const auto graphArea = getGraphArea();
        const double deltaSec = (static_cast<double>(dx) / std::max(1.0f, graphArea.getWidth())) * visibleSeconds;
        if (!playbackTakeTrace.empty())
        {
            takeViewLeftSec = panStartTakeLeftSec - deltaSec;
            if (std::abs(dx) > 2.0f)
                takeAutoFollow = false;
        }
        else
        {
            viewTimeOffsetSec = panStartTimeOffset - deltaSec;
        }

        centerMidi = panStartCenterMidi + (static_cast<double>(dy) / std::max(1.0f, graphArea.getHeight())) * visibleSemitones;
        manualScrollHoldSec = 8.0;

        clampViewport();
        syncScrollBars();
        repaint();
    }
}

void PitchGraphComponent::mouseUp(const juce::MouseEvent& e)
{
    if (pressedPianoMidi >= 0)
    {
        if (onPianoKeyTriggered)
            onPianoKeyTriggered(pressedPianoMidi, false);
        pressedPianoMidi = -1;
        repaint();
    }

    if (isPanning && !didDragPan && onTimelineClickPlay)
    {
        const auto graphArea = getGraphArea();
        const auto interactiveTimeline = graphArea.withBottom(static_cast<float>(getHeight() - kScrollBarSize));
        if (interactiveTimeline.contains(e.position))
        {
            if (!playbackTakeTrace.empty())
            {
                // Reaper-style absolute click-to-play: notes DO NOT move, playhead snaps right under click!
                const double targetSec = std::clamp(xToTakeSec(e.position.x, graphArea),
                                                    0.0, std::max(0.0, pinnedTakeDurationSec - 0.05));
                pinnedTakeCursorSec = targetSec;
                takeAutoFollow = true;
                syncScrollBars();
                onTimelineClickPlay(targetSec, true);
                repaint();
            }
            else if (songModeActive && latestSongSnap.loaded && !trace.empty())
            {
                // Find the exact song timestamp recorded at the clicked trace point (never jump to 0:00!)
                const double leftRel = viewTimeOffsetSec - visibleSeconds * kPlayheadAnchorFrac;
                const double normX = static_cast<double>(e.position.x - graphArea.getX()) / std::max(1.0, static_cast<double>(graphArea.getWidth()));
                const double clickedGraphSec = latestNowSec + leftRel + normX * visibleSeconds;

                double bestSongSec = -1.0;
                double bestDist = 1e9;
                for (const auto& pt : trace)
                {
                    if (pt.songTimeSec >= 0.0)
                    {
                        const double d = std::abs(pt.timeSec - clickedGraphSec);
                        if (d < bestDist)
                        {
                            bestDist = d;
                            bestSongSec = pt.songTimeSec;
                        }
                    }
                }

                if (bestSongSec >= 0.0 && bestDist < 2.0)
                    onTimelineClickPlay(bestSongSec, false);
            }
        }
    }

    isPanning = false;
    didDragPan = false;
}

void PitchGraphComponent::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (getGraphArea().contains(e.position))
        resetToLiveView();
}

void PitchGraphComponent::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Ctrl + Shift + Wheel or Alt + Wheel -> horizontal time zoom
    if ((e.mods.isCtrlDown() && e.mods.isShiftDown()) || e.mods.isAltDown())
    {
        visibleSeconds = std::clamp(visibleSeconds - wheel.deltaY * 2.4, 3.5, 24.0);
    }
    // Ctrl + Wheel -> vertical pitch zoom
    else if (e.mods.isCtrlDown())
    {
        visibleSemitones = std::clamp(visibleSemitones - wheel.deltaY * 6.0, 12.0, 54.0);
    }
    // Shift + Wheel -> horizontal time scroll
    else if (e.mods.isShiftDown())
    {
        if (!playbackTakeTrace.empty())
        {
            takeViewLeftSec -= wheel.deltaY * (visibleSeconds * 0.22);
            takeAutoFollow = false;
        }
        else
        {
            viewTimeOffsetSec -= wheel.deltaY * (visibleSeconds * 0.22);
        }
    }
    else
    {
        // Native 2D trackpad support (deltaX + deltaY simultaneously) and standard vertical wheel
        if (std::abs(wheel.deltaX) > 1e-4f)
        {
            if (!playbackTakeTrace.empty())
            {
                takeViewLeftSec -= wheel.deltaX * (visibleSeconds * 0.25);
                takeAutoFollow = false;
            }
            else
            {
                viewTimeOffsetSec -= wheel.deltaX * (visibleSeconds * 0.25);
            }
        }
        if (std::abs(wheel.deltaY) > 1e-4f)
        {
            centerMidi += wheel.deltaY * 4.5;
            manualScrollHoldSec = 8.0;
        }
    }

    if (std::abs(viewTimeOffsetSec) < 0.08)
        viewTimeOffsetSec = 0.0;

    clampViewport();
    syncScrollBars();
    repaint();
}

} // namespace vt
