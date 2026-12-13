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
    languageLabel.setFont(theme::makeFont(9.5f, true));
    languageLabel.setColour(juce::Label::textColourId, theme::textSecondary);
    languageLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(languageLabel);

    languageBox.onChange = [this]
    {
        if (updatingLangBox)
            return;
        const int id = languageBox.getSelectedId();
        Language pref = Language::Auto;
        if (id == 2) pref = Language::EnUS;
        else if (id == 3) pref = Language::PtBR;
        if (onLanguageChanged)
            onLanguageChanged(pref);
    };
    addAndMakeVisible(languageBox);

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

    refreshLanguage();
}

void TopMeterBar::syncLanguage(Language pref)
{
    updatingLangBox = true;
    const int selectedId = (pref == Language::EnUS) ? 2 : (pref == Language::PtBR ? 3 : 1);
    const juce::String detectedTag = (Localization::detectSystemLanguage() == Language::PtBR) ? " (PT-BR)" : " (EN-US)";
    languageBox.clear(juce::dontSendNotification);
    languageBox.addItem(tr("lang.auto") + detectedTag, 1);
    languageBox.addItem(tr("lang.enUS"), 2);
    languageBox.addItem(tr("lang.ptBR"), 3);
    languageBox.setSelectedId(selectedId, juce::dontSendNotification);
    updatingLangBox = false;
}

void TopMeterBar::refreshLanguage()
{
    languageLabel.setText(tr("lang.label"), juce::dontSendNotification);
    syncLanguage(Localization::get().getLanguagePreference());
    editorButton.setButtonText(isEditorOpen ? tr("btn.backToTrainer") : tr("btn.customize"));
    audioButton.setButtonText(tr("btn.audioIO"));
    repaint();
}

void TopMeterBar::setEditorToggleState(bool editorOpen)
{
    isEditorOpen = editorOpen;
    editorButton.setToggleState(editorOpen, juce::dontSendNotification);
    editorButton.setButtonText(editorOpen ? tr("btn.backToTrainer") : tr("btn.customize"));
}

void TopMeterBar::updateReadout(const PitchResult& pitch,
                                float inputPeak,
                                float noiseGateDb,
                                const SchedulerSnapshot& sched,
                                bool songModeActive,
                                bool takePlaybackActive)
{
    latestPitch = pitch;
    latestPeak = inputPeak;
    latestGateDb = noiseGateDb;
    hasTarget = sched.hasActiveTarget && !songModeActive && !takePlaybackActive;
    targetMidi = sched.activeTargetMidi;
    practiceMode = sched.mode;
    inSongMode = songModeActive;
    inTakePlayback = takePlaybackActive;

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
    auto area = getLocalBounds().reduced(12, 8);
    auto buttonArea = area.reduced(0, 5);

    if (showAudioButton)
    {
        audioButton.setBounds(buttonArea.removeFromRight(84));
        buttonArea.removeFromRight(6);
        area.removeFromRight(90);
    }
    editorButton.setBounds(buttonArea.removeFromRight(120));
    area.removeFromRight(128);

    auto langCol = area.removeFromRight(136);
    languageLabel.setBounds(langCol.removeFromTop(14));
    langCol.removeFromTop(2);
    languageBox.setBounds(langCol.removeFromTop(26));
}

void TopMeterBar::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgPanel);

    g.setColour(theme::borderSubtle);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

    auto bounds = getLocalBounds().reduced(14, 8);
    // Reserve right controls area (language + customize + optional audio button)
    bounds.removeFromRight(showAudioButton ? 368 : 278);

    // 1. App Brand + Mode Pill
    auto brandArea = bounds.removeFromLeft(168);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(15.5f, true));
    g.drawText(tr("app.title"), brandArea.removeFromTop(24), juce::Justification::centredLeft);

    const juce::String modeLabel = inTakePlayback
                                       ? tr("mode.takePlayback")
                                       : (inSongMode
                                              ? tr("mode.song")
                                              : ((practiceMode == PracticeMode::FreeSing)
                                                     ? tr("mode.free")
                                                     : (practiceMode == PracticeMode::Routine ? tr("mode.routine") : tr("mode.exercise"))));
    auto pillArea = brandArea.removeFromTop(18).withWidth(152).toFloat();
    g.setColour((inTakePlayback ? theme::pitchWarn : theme::accentIndigo).withAlpha(0.25f));
    g.fillRoundedRectangle(pillArea, 4.0f);
    g.setColour(inTakePlayback ? theme::pitchWarn : theme::accentCyan);
    g.setFont(theme::makeFont(10.0f, true));
    g.drawText(modeLabel, pillArea.toNearestInt(), juce::Justification::centred);

    bounds.removeFromLeft(10);

    // 2. Live Note + Hz Readout Card
    auto noteCard = bounds.removeFromLeft(138).toFloat();
    g.setColour(theme::bgDeep);
    g.fillRoundedRectangle(noteCard, 8.0f);
    g.setColour(theme::borderSubtle);
    g.drawRoundedRectangle(noteCard, 8.0f, 1.0f);

    const juce::String noteStr = latestPitch.voiced ? midiToNoteName(latestPitch.nearestMidiNote) : "--";
    const juce::String freqStr = latestPitch.voiced ? (juce::String(latestPitch.frequencyHz, 1) + " Hz") : tr("meter.listening");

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
    g.drawText(noteStr, noteInner.removeFromLeft(54), juce::Justification::centredLeft);

    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(11.5f, false));
    g.drawText(freqStr, noteInner.removeFromTop(20), juce::Justification::centredRight);

    const juce::String centsText = latestPitch.voiced
                                       ? ((smoothedCents >= 0.0 ? "+" : "") + juce::String(static_cast<int>(std::round(smoothedCents))) + " ct")
                                       : "0 ct";
    g.setColour(pitchCol);
    g.setFont(theme::makeFont(12.5f, true));
    g.drawText(centsText, noteInner, juce::Justification::centredRight);

    bounds.removeFromLeft(12);

    // 3. Cents Deviation Bar (-50 .. 0 .. +50)
    const int meterW = std::min(230, std::max(120, bounds.getWidth() - 150));
    auto centsArea = bounds.removeFromLeft(meterW);
    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(10.0f, true));
    g.drawText(hasTarget ? tr("meter.targetIntonation") : tr("meter.tuningCents"),
               centsArea.removeFromTop(15), juce::Justification::centred);

    auto barRect = centsArea.removeFromTop(18).reduced(4, 2).toFloat();
    g.setColour(theme::bgDeep);
    g.fillRoundedRectangle(barRect, 5.0f);

    const float center = barRect.getCentreX();
    const float sweetHalf = barRect.getWidth() * (15.0f / 100.0f);
    g.setColour(theme::pitchGood.withAlpha(0.20f));
    g.fillRect(center - sweetHalf, barRect.getY() + 1.0f, sweetHalf * 2.0f, barRect.getHeight() - 2.0f);

    g.setColour(theme::textSecondary.withAlpha(0.6f));
    g.drawVerticalLine(static_cast<int>(center), barRect.getY(), barRect.getBottom());

    if (latestPitch.voiced)
    {
        const float norm = static_cast<float>(std::clamp(smoothedCents / 50.0, -1.0, 1.0));
        const float indX = center + norm * (barRect.getWidth() * 0.48f);

        g.setColour(pitchCol.withAlpha(0.45f));
        const float x0 = std::min(center, indX);
        g.fillRect(x0, barRect.getY() + 3.0f, std::abs(indX - center), barRect.getHeight() - 6.0f);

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

    bounds.removeFromLeft(12);

    // 4. Mic Input Level Meter + Gate Marker
    if (bounds.getWidth() >= 100)
    {
        auto micArea = bounds.removeFromLeft(std::min(148, bounds.getWidth()));
        g.setColour(theme::textSecondary);
        g.setFont(theme::makeFont(10.0f, true));
        g.drawText(tr("meter.micInputGate"), micArea.removeFromTop(15), juce::Justification::centredLeft);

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

        const float gateX = meterRect.getX() + meterRect.getWidth() * normGate;
        g.setColour(theme::pitchWarn);
        g.drawVerticalLine(static_cast<int>(gateX), meterRect.getY() - 2.0f, meterRect.getBottom() + 2.0f);

        g.setColour(theme::borderSubtle);
        g.drawRoundedRectangle(meterRect, 4.0f, 1.0f);

        g.setColour(theme::textMuted);
        g.setFont(theme::makeFont(9.5f));
        g.drawText(tr("meter.gatePrefix") + juce::String(static_cast<int>(std::round(latestGateDb))) + " dB",
                   micArea, juce::Justification::centredLeft);
    }
}

} // namespace vt
