#include "TopMeterBar.h"
#include "Theme.h"
#include "../model/VocalModels.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace vt
{

TopMeterBar::TopMeterBar(bool showAudioSettingsButton)
    : showAudioButton(showAudioSettingsButton)
{
    editorButton.setClickingTogglesState(false);
    editorButton.onClick = [this]
    {
        if (onToggleEditorClicked)
            onToggleEditorClicked();
    };
    addAndMakeVisible(editorButton);

    audioButton.onClick = [this]
    {
        if (onAudioSettingsClicked)
            onAudioSettingsClicked();
    };
    if (showAudioButton)
        addAndMakeVisible(audioButton);
}

void TopMeterBar::setEditorToggleState(bool editorOpen)
{
    editorButton.setToggleState(editorOpen, juce::dontSendNotification);
    editorButton.setButtonText(editorOpen ? "Back to Trainer" : "Customize");
}

void TopMeterBar::updateReadout(const PitchResult& pitch,
                                float inputPeak,
                                float noiseGateDb,
                                const SchedulerSnapshot& sched)
{
    latestPitch = pitch;
    latestPeak = inputPeak;
    latestGateDb = noiseGateDb;
    hasTarget = sched.hasActiveTarget;
    targetMidi = sched.activeTargetMidi;
    practiceMode = sched.mode;

    if (pitch.voiced)
    {
        const double centsToShow = hasTarget
                                       ? std::clamp((pitch.midiNote - targetMidi) * 100.0, -50.0, 50.0)
                                       : pitch.centsOff;
        smoothedCents = smoothedCents * 0.65 + centsToShow * 0.35;
    }
    else
    {
        smoothedCents *= 0.80;
    }

    repaint();
}

void TopMeterBar::resized()
{
    auto area = getLocalBounds().reduced(12, 12);
    if (showAudioButton)
    {
        audioButton.setBounds(area.removeFromRight(92));
        area.removeFromRight(8);
    }
    editorButton.setBounds(area.removeFromRight(120));
}

void TopMeterBar::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgPanel);

    // Bottom divider
    g.setColour(theme::borderSubtle);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

    auto bounds = getLocalBounds().reduced(14, 8);
    // Reserve right buttons area
    bounds.removeFromRight(showAudioButton ? 236 : 136);

    // 1. App Brand + Mode Pill
    auto brandArea = bounds.removeFromLeft(165);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(16.0f, true));
    g.drawText("VOCAL TRAINER", brandArea.removeFromTop(24), juce::Justification::centredLeft);

    const juce::String modeLabel = (practiceMode == PracticeMode::FreeSing)
                                       ? "FREE SING"
                                       : (practiceMode == PracticeMode::Routine ? "WARM-UP ROUTINE" : "SINGLE EXERCISE");
    auto pillArea = brandArea.removeFromTop(18).withWidth(116).toFloat();
    g.setColour(theme::accentIndigo.withAlpha(0.25f));
    g.fillRoundedRectangle(pillArea, 4.0f);
    g.setColour(theme::accentCyan);
    g.setFont(theme::makeFont(10.5f, true));
    g.drawText(modeLabel, pillArea.toNearestInt(), juce::Justification::centred);

    bounds.removeFromLeft(12);

    // 2. Live Note + Hz Readout Card
    auto noteCard = bounds.removeFromLeft(138).toFloat();
    g.setColour(theme::bgDeep);
    g.fillRoundedRectangle(noteCard, 8.0f);
    g.setColour(theme::borderSubtle);
    g.drawRoundedRectangle(noteCard, 8.0f, 1.0f);

    const juce::String noteStr = latestPitch.voiced ? midiToNoteName(latestPitch.nearestMidiNote) : "--";
    const juce::String freqStr = latestPitch.voiced ? (juce::String(latestPitch.frequencyHz, 1) + " Hz") : "Listening...";

    juce::Colour pitchCol = theme::textMuted;
    if (latestPitch.voiced)
    {
        const double absC = std::abs(smoothedCents);
        if (absC <= 15.0) pitchCol = theme::pitchGood;
        else if (absC <= 30.0) pitchCol = theme::pitchWarn;
        else pitchCol = theme::pitchOff;
    }

    auto noteInner = noteCard.toNearestInt().reduced(10, 4);
    g.setColour(pitchCol);
    g.setFont(theme::makeFont(26.0f, true));
    g.drawText(noteStr, noteInner.removeFromLeft(56), juce::Justification::centredLeft);

    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(12.0f, false));
    g.drawText(freqStr, noteInner.removeFromTop(20), juce::Justification::centredRight);

    const juce::String centsText = latestPitch.voiced
                                       ? ((smoothedCents >= 0.0 ? "+" : "") + juce::String(static_cast<int>(std::round(smoothedCents))) + " ct")
                                       : "0 ct";
    g.setColour(pitchCol);
    g.setFont(theme::makeFont(12.5f, true));
    g.drawText(centsText, noteInner, juce::Justification::centredRight);

    bounds.removeFromLeft(14);

    // 3. Cents Deviation Bar (-50 .. 0 .. +50)
    const int meterW = std::min(260, std::max(140, bounds.getWidth() - 170));
    auto centsArea = bounds.removeFromLeft(meterW);
    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(10.5f, true));
    g.drawText(hasTarget ? "TARGET INTONATION" : "TUNING (CENTS)", centsArea.removeFromTop(15), juce::Justification::centred);

    auto barRect = centsArea.removeFromTop(18).reduced(4, 2).toFloat();
    g.setColour(theme::bgDeep);
    g.fillRoundedRectangle(barRect, 5.0f);

    // Green +-15 cents sweet spot
    const float center = barRect.getCentreX();
    const float sweetHalf = barRect.getWidth() * (15.0f / 100.0f);
    g.setColour(theme::pitchGood.withAlpha(0.20f));
    g.fillRect(center - sweetHalf, barRect.getY() + 1.0f, sweetHalf * 2.0f, barRect.getHeight() - 2.0f);

    // Center tick
    g.setColour(theme::textSecondary.withAlpha(0.6f));
    g.drawVerticalLine(static_cast<int>(center), barRect.getY(), barRect.getBottom());

    if (latestPitch.voiced)
    {
        const float norm = static_cast<float>(std::clamp(smoothedCents / 50.0, -1.0, 1.0));
        const float indX = center + norm * (barRect.getWidth() * 0.48f);

        // Fill from center to needle
        g.setColour(pitchCol.withAlpha(0.45f));
        const float x0 = std::min(center, indX);
        g.fillRect(x0, barRect.getY() + 3.0f, std::abs(indX - center), barRect.getHeight() - 6.0f);

        // Glowing needle pill
        g.setColour(pitchCol);
        g.fillRoundedRectangle(indX - 3.0f, barRect.getY() - 1.0f, 6.0f, barRect.getHeight() + 2.0f, 3.0f);
    }

    g.setColour(theme::borderSubtle);
    g.drawRoundedRectangle(barRect, 5.0f, 1.0f);

    g.setColour(theme::textMuted);
    g.setFont(theme::makeFont(9.5f));
    auto labelRow = centsArea;
    g.drawText("-50", labelRow, juce::Justification::centredLeft);
    g.drawText("0", labelRow, juce::Justification::centred);
    g.drawText("+50", labelRow, juce::Justification::centredRight);

    bounds.removeFromLeft(16);

    // 4. Mic Input Level Meter + Gate Marker
    if (bounds.getWidth() >= 110)
    {
        auto micArea = bounds.removeFromLeft(std::min(155, bounds.getWidth()));
        g.setColour(theme::textSecondary);
        g.setFont(theme::makeFont(10.5f, true));
        g.drawText("MIC INPUT & GATE", micArea.removeFromTop(15), juce::Justification::centredLeft);

        auto meterRect = micArea.removeFromTop(14).reduced(0, 1).toFloat();
        g.setColour(theme::bgDeep);
        g.fillRoundedRectangle(meterRect, 4.0f);

        const float peakDb = (latestPeak > 1e-6f) ? juce::Decibels::gainToDecibels(latestPeak) : -60.0f;
        const float normLevel = std::clamp((peakDb + 60.0f) / 60.0f, 0.0f, 1.0f);
        const float normGate = std::clamp((latestGateDb + 60.0f) / 60.0f, 0.0f, 1.0f);

        const bool aboveGate = peakDb >= latestGateDb;
        const juce::Colour lvlCol = (peakDb > -3.0f)
                                        ? theme::pitchOff
                                        : (aboveGate ? theme::pitchGood : theme::textMuted);

        g.setColour(lvlCol);
        g.fillRoundedRectangle(meterRect.withWidth(meterRect.getWidth() * normLevel), 4.0f);

        // Noise gate threshold marker line
        const float gateX = meterRect.getX() + meterRect.getWidth() * normGate;
        g.setColour(theme::pitchWarn);
        g.drawVerticalLine(static_cast<int>(gateX), meterRect.getY() - 2.0f, meterRect.getBottom() + 2.0f);

        g.setColour(theme::borderSubtle);
        g.drawRoundedRectangle(meterRect, 4.0f, 1.0f);

        g.setColour(theme::textMuted);
        g.setFont(theme::makeFont(9.5f));
        g.drawText("Gate: " + juce::String(static_cast<int>(std::round(latestGateDb))) + " dB",
                   micArea, juce::Justification::centredLeft);
    }
}

} // namespace vt
