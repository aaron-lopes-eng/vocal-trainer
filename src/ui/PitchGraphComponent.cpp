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
}

void PitchGraphComponent::setUserProfile(const UserProfile& profile)
{
    userProfile = profile;
    const double mid = 0.5 * static_cast<double>(profile.lowMidiNote + profile.highMidiNote);
    const double span = std::max(18.0, static_cast<double>(profile.highMidiNote - profile.lowMidiNote) + 6.0);
    centerMidi = mid;
    visibleSemitones = std::clamp(span, 18.0, 42.0);
    repaint();
}

void PitchGraphComponent::clearTrace()
{
    trace.clear();
    repaint();
}

void PitchGraphComponent::pushFrame(double nowSec, const PitchResult& pitch, const SchedulerSnapshot& sched)
{
    latestNowSec = nowSec;
    latestPitch = pitch;
    latestSched = sched;

    TracePoint pt;
    pt.timeSec = nowSec;
    pt.voiced = pitch.voiced;
    pt.midiNote = pitch.midiNote;
    pt.hasTarget = sched.hasActiveTarget;
    if (pitch.voiced)
    {
        pt.centsError = sched.hasActiveTarget
                            ? (pitch.midiNote - sched.activeTargetMidi) * 100.0
                            : pitch.centsOff;
    }

    trace.push_back(pt);

    const double cutoff = nowSec - (kHistorySeconds + 0.5);
    while (!trace.empty() && trace.front().timeSec < cutoff)
        trace.pop_front();

    // Gently track active exercise key center unless user manually scrolled recently
    if (manualScrollHoldSec > 0.0)
    {
        manualScrollHoldSec = std::max(0.0, manualScrollHoldSec - (1.0 / 60.0));
    }
    else if (sched.playing && sched.mode != PracticeMode::FreeSing && sched.currentRootMidi > 0)
    {
        const double desiredCenter = static_cast<double>(sched.currentRootMidi) + 4.5;
        centerMidi = centerMidi * 0.94 + desiredCenter * 0.06;
    }

    repaint();
}

bool PitchGraphComponent::isBlackKey(int midi) noexcept
{
    const int pc = ((midi % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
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
    return std::clamp(static_cast<int>(std::round(topMidi - norm * visibleSemitones)), 24, 108);
}

float PitchGraphComponent::relSecToX(double relSec, juce::Rectangle<float> graphArea) const noexcept
{
    // Playhead (relSec == 0) sits at kHistorySeconds / (kHistorySeconds + kFutureSeconds)
    const double totalSpan = kHistorySeconds + kFutureSeconds;
    const double norm = (relSec + kHistorySeconds) / totalSpan;
    return graphArea.getX() + static_cast<float>(norm) * graphArea.getWidth();
}

void PitchGraphComponent::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgDeep);

    auto full = getLocalBounds().toFloat();
    auto pianoArea = full.removeFromLeft(static_cast<float>(kPianoWidth));
    auto graphArea = full;

    drawGridAndMarkers(g, graphArea);
    drawTargets(g, graphArea);
    drawPitchTrace(g, graphArea);
    drawExerciseBanner(g, graphArea);
    drawPianoStrip(g, pianoArea);
}

void PitchGraphComponent::drawGridAndMarkers(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    const int minMidi = std::max(24, static_cast<int>(std::floor(centerMidi - visibleSemitones * 0.5)) - 1);
    const int maxMidi = std::min(108, static_cast<int>(std::ceil(centerMidi + visibleSemitones * 0.5)) + 1);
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
        if (!inRange)
            rowCol = rowCol.darker(0.32f);

        g.setColour(rowCol);
        g.fillRect(graphArea.getX(), y0, graphArea.getWidth(), rowH);

        // Subtle semitone center line (stronger on C notes)
        const bool isC = ((m % 12) == 0);
        g.setColour(isC ? theme::borderBright.withAlpha(0.50f) : theme::borderSubtle.withAlpha(0.22f));
        g.drawHorizontalLine(static_cast<int>(std::round(y0 + rowH)), graphArea.getX(), graphArea.getRight());
    }

    // Subtle vertical time ticks every 1 second
    for (int sec = -4; sec <= 4; ++sec)
    {
        if (sec == 0) continue;
        const float x = relSecToX(static_cast<double>(sec), graphArea);
        g.setColour(theme::borderSubtle.withAlpha(0.22f));
        g.drawVerticalLine(static_cast<int>(std::round(x)), graphArea.getY(), graphArea.getBottom());
    }

    // Vocal range boundary lines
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

        auto tagRect = juce::Rectangle<float>(graphArea.getRight() - 88.0f, y - 16.0f, 82.0f, 15.0f);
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

    // Playhead ("NOW") vertical line
    const float nowX = relSecToX(0.0, graphArea);
    g.setColour(theme::accentCyan.withAlpha(0.12f));
    g.fillRect(nowX - 2.0f, graphArea.getY(), 4.0f, graphArea.getHeight());
    g.setColour(theme::accentCyan.withAlpha(0.75f));
    g.drawVerticalLine(static_cast<int>(std::round(nowX)), graphArea.getY(), graphArea.getBottom());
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

            // Outer target block
            g.setColour((isActiveNow ? theme::accentCyan : theme::accentIndigo).withAlpha(isActiveNow ? 0.30f : 0.20f));
            g.fillRoundedRectangle(rect, 4.0f);

            // Inner +-15 cents sweet band
            const float sweetH = std::max(3.0f, rowH * 0.30f);
            g.setColour(theme::pitchGood.withAlpha(isActiveNow ? 0.28f : 0.14f));
            g.fillRect(rect.getX() + 1.0f, cy - sweetH * 0.5f, std::max(0.0f, rect.getWidth() - 2.0f), sweetH);

            // Center line + crisp border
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

void PitchGraphComponent::drawPitchTrace(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    if (trace.size() < 2)
        return;

    g.saveState();
    g.reduceClipRegion(graphArea.toNearestInt());

    for (size_t i = 1; i < trace.size(); ++i)
    {
        const auto& p0 = trace[i - 1];
        const auto& p1 = trace[i];
        if (!p0.voiced || !p1.voiced)
            continue;

        // Break curve across big time gaps or huge octave leaps
        if ((p1.timeSec - p0.timeSec) > 0.18 || std::abs(p1.midiNote - p0.midiNote) > 7.0)
            continue;

        const float x0 = relSecToX(p0.timeSec - latestNowSec, graphArea);
        const float x1 = relSecToX(p1.timeSec - latestNowSec, graphArea);
        const float y0 = midiToY(p0.midiNote, graphArea);
        const float y1 = midiToY(p1.midiNote, graphArea);

        const auto col = colorForCentsError(std::abs(p1.centsError), p1.hasTarget);

        // Subtle outer glow
        g.setColour(col.withAlpha(0.24f));
        g.drawLine(x0, y0, x1, y1, 6.5f);

        // Crisp core pitch curve
        g.setColour(col);
        g.drawLine(x0, y0, x1, y1, 2.6f);
    }

    // Live glowing pitch head dot at playhead
    if (latestPitch.voiced)
    {
        const float nowX = relSecToX(0.0, graphArea);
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

    g.restoreState();
}

void PitchGraphComponent::drawExerciseBanner(juce::Graphics& g, juce::Rectangle<float> graphArea) const
{
    if (latestSched.mode == PracticeMode::FreeSing)
    {
        auto pill = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f, 380.0f, 32.0f);
        g.setColour(theme::bgPanel.withAlpha(0.84f));
        g.fillRoundedRectangle(pill, 8.0f);
        g.setColour(theme::borderSubtle);
        g.drawRoundedRectangle(pill, 8.0f, 1.0f);

        g.setColour(theme::textSecondary);
        g.setFont(theme::makeFont(12.5f));
        g.drawText(tr("graph.freeBanner"),
                   pill.toNearestInt().reduced(10, 0), juce::Justification::centredLeft);
        return;
    }

    const float bannerW = std::min(graphArea.getWidth() - 28.0f, 680.0f);
    auto banner = juce::Rectangle<float>(graphArea.getX() + 14.0f, graphArea.getY() + 12.0f, bannerW, 56.0f);

    g.setColour(theme::bgPanel.withAlpha(0.90f));
    g.fillRoundedRectangle(banner, 10.0f);
    g.setColour(latestSched.playing ? theme::accentCyan.withAlpha(0.55f) : theme::borderSubtle);
    g.drawRoundedRectangle(banner, 10.0f, 1.2f);

    auto inner = banner.toNearestInt().reduced(12, 6);

    // Left: Big Syllable Cue badge
    auto cueBox = inner.removeFromLeft(162).toFloat();
    g.setColour(theme::accentIndigo.withAlpha(0.28f));
    g.fillRoundedRectangle(cueBox, 6.0f);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(14.5f, true));
    g.drawText(latestSched.syllableCue.isNotEmpty() ? latestSched.syllableCue : tr("graph.sing"),
               cueBox.toNearestInt().reduced(4, 0), juce::Justification::centred);

    inner.removeFromLeft(12);

    // Top line: Exercise name + Key & Progress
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

    // Bottom line: Technique tip or Completed status
    g.setColour(latestSched.completed ? theme::pitchGood : theme::textSecondary);
    g.setFont(theme::makeFont(12.0f));
    const juce::String subText = latestSched.completed
                                     ? tr("graph.completed")
                                     : latestSched.techniqueTip;
    g.drawText(subText, inner, juce::Justification::centredLeft, true);
}

void PitchGraphComponent::drawPianoStrip(juce::Graphics& g, juce::Rectangle<float> pianoArea) const
{
    g.setColour(theme::bgPanel);
    g.fillRect(pianoArea);

    const int minMidi = std::max(24, static_cast<int>(std::floor(centerMidi - visibleSemitones * 0.5)) - 1);
    const int maxMidi = std::min(108, static_cast<int>(std::ceil(centerMidi + visibleSemitones * 0.5)) + 1);
    const float rowH = pianoArea.getHeight() / static_cast<float>(visibleSemitones);

    for (int m = minMidi; m <= maxMidi; ++m)
    {
        const float cy = midiToY(static_cast<double>(m), pianoArea);
        const float y0 = cy - rowH * 0.5f;
        const bool black = isBlackKey(m);
        const bool isPressed = (m == pressedPianoMidi);
        const bool isSung = (latestPitch.voiced && latestPitch.nearestMidiNote == m);
        const bool isTarget = (latestSched.hasActiveTarget && static_cast<int>(std::round(latestSched.activeTargetMidi)) == m);

        auto keyRect = juce::Rectangle<float>(pianoArea.getX() + 2.0f, y0 + 0.5f, pianoArea.getWidth() - 4.0f, std::max(2.0f, rowH - 1.0f));

        juce::Colour fill = black ? juce::Colour(0xff141926) : juce::Colour(0xffcfd8ea);
        if (isPressed)
            fill = theme::accentCyan;
        else if (isSung)
            fill = theme::pitchGood;
        else if (isTarget)
            fill = theme::accentIndigo.brighter(0.25f);

        if (black)
        {
            g.setColour(fill);
            g.fillRoundedRectangle(keyRect.withWidth(keyRect.getWidth() * 0.72f), 2.5f);
        }
        else
        {
            g.setColour(fill);
            g.fillRoundedRectangle(keyRect, 2.5f);
        }

        // Label C notes, active root, pressed key, or sung note
        const bool isC = ((m % 12) == 0);
        if (isC || isPressed || isSung || (latestSched.mode != PracticeMode::FreeSing && m == latestSched.currentRootMidi))
        {
            g.setColour((black && !isPressed && !isSung && !isTarget) ? theme::textSecondary : juce::Colour(0xff0b0f18));
            g.setFont(theme::makeFont(std::clamp(rowH * 0.58f, 8.5f, 11.5f), isC || isSung));
            g.drawText(midiToNoteName(m), keyRect.toNearestInt().reduced(4, 0), juce::Justification::centredRight);
        }
    }

    g.setColour(theme::borderSubtle);
    g.drawVerticalLine(static_cast<int>(pianoArea.getRight()) - 1, pianoArea.getY(), pianoArea.getBottom());
}

void PitchGraphComponent::mouseDown(const juce::MouseEvent& e)
{
    auto full = getLocalBounds().toFloat();
    auto pianoArea = full.removeFromLeft(static_cast<float>(kPianoWidth));

    if (pianoArea.contains(e.position))
    {
        const int midi = yToMidi(e.position.y, pianoArea);
        pressedPianoMidi = midi;
        if (onPianoKeyTriggered)
            onPianoKeyTriggered(midi, true);
        repaint();
    }
}

void PitchGraphComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (pressedPianoMidi < 0)
        return;

    auto full = getLocalBounds().toFloat();
    auto pianoArea = full.removeFromLeft(static_cast<float>(kPianoWidth));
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
}

void PitchGraphComponent::mouseUp(const juce::MouseEvent&)
{
    if (pressedPianoMidi >= 0)
    {
        if (onPianoKeyTriggered)
            onPianoKeyTriggered(pressedPianoMidi, false);
        pressedPianoMidi = -1;
        repaint();
    }
}

void PitchGraphComponent::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCtrlDown())
    {
        visibleSemitones = std::clamp(visibleSemitones - wheel.deltaY * 6.0, 14.0, 48.0);
    }
    else
    {
        centerMidi = std::clamp(centerMidi + wheel.deltaY * 4.5, 32.0, 92.0);
        manualScrollHoldSec = 5.0;
    }
    repaint();
}

} // namespace vt
