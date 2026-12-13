#include "SongTransportBar.h"
#include "Theme.h"
#include "../model/Localization.h"
#include "../model/VocalModels.h"
#include <algorithm>
#include <cmath>

namespace vt
{

SongTransportBar::SongTransportBar()
{
    setOpaque(true);

    restartBtn.onClick  = [this] { if (onRestart) onRestart(); };
    back10Btn.onClick   = [this] { if (onSkip) onSkip(-10.0); };
    back5Btn.onClick    = [this] { if (onSkip) onSkip(-5.0); };
    playPauseBtn.onClick = [this] { if (onPlayPause) onPlayPause(); };
    stopBtn.onClick     = [this] { if (onStop) onStop(); };
    fwd5Btn.onClick     = [this] { if (onSkip) onSkip(+5.0); };
    fwd10Btn.onClick    = [this] { if (onSkip) onSkip(+10.0); };
    recTrackBtn.onClick = [this] { if (onToggleRecWithTrack) onToggleRecWithTrack(); };

    setABtn.onClick     = [this] { if (onSetA) onSetA(); };
    setBBtn.onClick     = [this] { if (onSetB) onSetB(); };
    loopToggle.onClick  = [this] { if (onLoopToggled) onLoopToggled(loopToggle.getToggleState()); };
    clearABBtn.onClick  = [this] { if (onClearLoop) onClearLoop(); };
    muteBtn.onClick     = [this] { if (onToggleMute) onToggleMute(); };

    openYtBtn.onClick = [this]
    {
        if (latestSourceUrl.isNotEmpty())
            juce::URL(latestSourceUrl).launchInDefaultBrowser();
    };

    playPauseBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);

    for (auto* c : std::initializer_list<juce::Component*>{
             &restartBtn, &back10Btn, &back5Btn, &playPauseBtn, &stopBtn,
             &fwd5Btn, &fwd10Btn, &recTrackBtn,
             &setABtn, &setBBtn, &loopToggle, &clearABBtn, &muteBtn, &openYtBtn })
    {
        addAndMakeVisible(c);
    }

    refreshLanguage();
}

juce::String SongTransportBar::formatMmSs(double sec)
{
    const int s = std::max(0, static_cast<int>(std::floor(sec)));
    const int m = s / 60;
    const int r = s % 60;
    return juce::String(m).paddedLeft('0', 2) + ":" + juce::String(r).paddedLeft('0', 2);
}

void SongTransportBar::refreshLanguage()
{
    stopBtn.setButtonText(tr("song.stop"));
    setABtn.setButtonText(tr("song.setA"));
    setBBtn.setButtonText(tr("song.setB"));
    loopToggle.setButtonText(tr("song.loopAB"));
    clearABBtn.setButtonText(tr("song.clearAB"));
    openYtBtn.setButtonText(tr("song.openYt"));
    playPauseBtn.setButtonText(latestSnap.playing ? tr("song.pause") : tr("song.play"));
    muteBtn.setButtonText(latestSnap.muted ? tr("song.muted") : tr("song.mute"));
    recTrackBtn.setButtonText(latestRecording ? (tr("ctrl.stopRec") + " " + formatDuration(latestRecSeconds)) : tr("song.recWithTrack"));
    repaint();
}

void SongTransportBar::updateState(const BackingTrackSnapshot& snap,
                                   const juce::String& sourceUrl,
                                   bool isRecording,
                                   double recordingSeconds,
                                   bool hasTakeRegion,
                                   double takeStartSec,
                                   double takeEndSec)
{
    latestSnap = snap;
    latestSourceUrl = sourceUrl;
    latestRecording = isRecording;
    latestRecSeconds = recordingSeconds;
    latestHasTakeRegion = hasTakeRegion;
    latestTakeStartSec = takeStartSec;
    latestTakeEndSec = takeEndSec;

    const bool hasTrack = snap.loaded;
    restartBtn.setEnabled(hasTrack);
    back10Btn.setEnabled(hasTrack);
    back5Btn.setEnabled(hasTrack);
    playPauseBtn.setEnabled(hasTrack);
    stopBtn.setEnabled(hasTrack);
    fwd5Btn.setEnabled(hasTrack);
    fwd10Btn.setEnabled(hasTrack);
    recTrackBtn.setEnabled(true);
    setABtn.setEnabled(hasTrack);
    setBBtn.setEnabled(hasTrack);
    loopToggle.setEnabled(hasTrack);
    clearABBtn.setEnabled(hasTrack && (snap.loopEnabled || snap.loopASeconds > 0.05 || snap.loopBSeconds < snap.durationSeconds - 0.1));
    muteBtn.setEnabled(hasTrack);
    openYtBtn.setVisible(sourceUrl.isNotEmpty());

    playPauseBtn.setButtonText(snap.playing ? tr("song.pause") : tr("song.play"));
    playPauseBtn.setToggleState(snap.playing, juce::dontSendNotification);

    muteBtn.setButtonText(snap.muted ? tr("song.muted") : tr("song.mute"));
    muteBtn.setToggleState(snap.muted, juce::dontSendNotification);
    muteBtn.setColour(juce::TextButton::buttonColourId, snap.muted ? theme::pitchWarn : theme::bgElevated);

    recTrackBtn.setToggleState(isRecording, juce::dontSendNotification);
    recTrackBtn.setColour(juce::TextButton::buttonColourId, isRecording ? theme::pitchOff : theme::pitchOff.withAlpha(0.32f));
    recTrackBtn.setColour(juce::TextButton::buttonOnColourId, theme::pitchOff);
    const juce::String idleRecLabel = hasTrack ? tr("song.recWithTrack") : tr("ctrl.rec");
    recTrackBtn.setButtonText(isRecording ? (tr("ctrl.stopRec") + " " + formatDuration(recordingSeconds)) : idleRecLabel);

    loopToggle.setToggleState(snap.loopEnabled, juce::dontSendNotification);
    repaint();
}

void SongTransportBar::seekAtMouseX(float x)
{
    if (!latestSnap.loaded || latestSnap.durationSeconds <= 0.05 || timelineRect.getWidth() <= 1.0f)
        return;

    const double norm = std::clamp(static_cast<double>(x - timelineRect.getX()) / static_cast<double>(timelineRect.getWidth()), 0.0, 1.0);
    if (onSeek)
        onSeek(norm * latestSnap.durationSeconds);
}

void SongTransportBar::mouseDown(const juce::MouseEvent& e)
{
    if (timelineRect.expanded(0.0f, 6.0f).contains(e.position) && latestSnap.loaded)
    {
        scrubbingTimeline = true;
        seekAtMouseX(e.position.x);
    }
}

void SongTransportBar::mouseDrag(const juce::MouseEvent& e)
{
    if (scrubbingTimeline)
        seekAtMouseX(e.position.x);
}

void SongTransportBar::mouseUp(const juce::MouseEvent&)
{
    scrubbingTimeline = false;
}

void SongTransportBar::resized()
{
    auto area = getLocalBounds().reduced(12, 6);

    // Top row: timeline scrubber + right time label + optional Open YT button
    auto topRow = area.removeFromTop(24);
    if (openYtBtn.isVisible())
    {
        openYtBtn.setBounds(topRow.removeFromRight(72).reduced(0, 1));
        topRow.removeFromRight(8);
    }
    // Reserve space for time readout text painted on right of timeline
    topRow.removeFromRight(120);
    timelineRect = topRow.reduced(0, 5).toFloat();

    area.removeFromTop(6);

    // Bottom row: full media controls + Rec+Track + A/B loop + Mute
    auto row = area.removeFromTop(28);
    restartBtn.setBounds(row.removeFromLeft(34));
    row.removeFromLeft(3);
    back10Btn.setBounds(row.removeFromLeft(44));
    row.removeFromLeft(3);
    back5Btn.setBounds(row.removeFromLeft(38));
    row.removeFromLeft(5);
    playPauseBtn.setBounds(row.removeFromLeft(96));
    row.removeFromLeft(4);
    stopBtn.setBounds(row.removeFromLeft(50));
    row.removeFromLeft(5);
    fwd5Btn.setBounds(row.removeFromLeft(38));
    row.removeFromLeft(3);
    fwd10Btn.setBounds(row.removeFromLeft(44));
    row.removeFromLeft(10);

    recTrackBtn.setBounds(row.removeFromLeft(116));
    row.removeFromLeft(10);

    muteBtn.setBounds(row.removeFromRight(62));
    row.removeFromRight(6);
    clearABBtn.setBounds(row.removeFromRight(72));
    row.removeFromRight(4);
    loopToggle.setBounds(row.removeFromRight(74));
    row.removeFromRight(4);
    setBBtn.setBounds(row.removeFromRight(58));
    row.removeFromRight(4);
    setABtn.setBounds(row.removeFromRight(58));
}

void SongTransportBar::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgElevated.darker(0.25f));
    g.setColour(theme::borderSubtle);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));

    // Draw interactive timeline bar with A/B loop region highlight
    g.setColour(theme::bgDeep);
    g.fillRoundedRectangle(timelineRect, 5.0f);

    if (latestSnap.loaded && latestSnap.durationSeconds > 0.05)
    {
        const double dur = latestSnap.durationSeconds;
        const float w = timelineRect.getWidth();

        // A/B loop region highlight
        const bool hasCustomLoop = latestSnap.loopEnabled
                                   || latestSnap.loopASeconds > 0.05
                                   || latestSnap.loopBSeconds < dur - 0.1;
        if (hasCustomLoop)
        {
            const float xA = timelineRect.getX() + static_cast<float>(std::clamp(latestSnap.loopASeconds / dur, 0.0, 1.0)) * w;
            const float xB = timelineRect.getX() + static_cast<float>(std::clamp(latestSnap.loopBSeconds / dur, 0.0, 1.0)) * w;
            const auto loopCol = latestSnap.loopEnabled ? theme::pitchWarn : theme::textSecondary;
            g.setColour(loopCol.withAlpha(0.28f));
            g.fillRoundedRectangle(xA, timelineRect.getY(), std::max(3.0f, xB - xA), timelineRect.getHeight(), 3.0f);

            g.setColour(loopCol);
            g.fillRect(xA - 1.0f, timelineRect.getY() - 2.0f, 2.0f, timelineRect.getHeight() + 4.0f);
            g.fillRect(xB - 1.0f, timelineRect.getY() - 2.0f, 2.0f, timelineRect.getHeight() + 4.0f);
        }

        // Recorded take clip indicator (shows where the pinned take lives on this backing track)
        if (latestHasTakeRegion && latestTakeEndSec > latestTakeStartSec + 0.05)
        {
            const float tx0 = timelineRect.getX() + static_cast<float>(std::clamp(latestTakeStartSec / dur, 0.0, 1.0)) * w;
            const float tx1 = timelineRect.getX() + static_cast<float>(std::clamp(latestTakeEndSec / dur, 0.0, 1.0)) * w;
            const float clipW = std::max(4.0f, tx1 - tx0);
            g.setColour(theme::pitchGood.withAlpha(0.42f));
            g.fillRoundedRectangle(tx0, timelineRect.getY() + 1.0f, clipW, timelineRect.getHeight() - 2.0f, 3.0f);
            g.setColour(theme::pitchGood.withAlpha(0.95f));
            g.fillRect(tx0, timelineRect.getBottom() - 3.0f, clipW, 3.0f);
        }

        // Progress fill
        const float posNorm = static_cast<float>(std::clamp(latestSnap.positionSeconds / dur, 0.0, 1.0));
        const float playX = timelineRect.getX() + posNorm * w;
        g.setColour(latestSnap.muted ? theme::textMuted : theme::accentCyan);
        g.fillRoundedRectangle(timelineRect.withWidth(std::max(0.0f, playX - timelineRect.getX())), 5.0f);

        // Playhead thumb
        const float cy = timelineRect.getCentreY();
        g.setColour(juce::Colours::white);
        g.fillEllipse(playX - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour(latestRecording ? theme::pitchOff : theme::accentCyan);
        g.drawEllipse(playX - 6.0f, cy - 6.0f, 12.0f, 12.0f, 2.0f);
    }

    g.setColour(theme::borderBright.withAlpha(0.7f));
    g.drawRoundedRectangle(timelineRect, 5.0f, 1.0f);

    // Time readout right next to timeline
    auto timeArea = juce::Rectangle<int>(static_cast<int>(timelineRect.getRight()) + 8,
                                         6, 112, 24);
    const juce::String timeStr = latestSnap.loaded
                                     ? (formatMmSs(latestSnap.positionSeconds) + " / " + formatMmSs(latestSnap.durationSeconds))
                                     : "00:00 / 00:00";
    g.setColour(latestRecording ? theme::pitchOff : theme::accentCyan);
    g.setFont(theme::makeFont(11.5f, true));
    g.drawText(timeStr, timeArea, juce::Justification::centredRight);
}

} // namespace vt
