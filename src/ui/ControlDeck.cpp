#include "ControlDeck.h"
#include "Theme.h"
#include "../model/Localization.h"

namespace vt
{

void applyControlDeckPatch(UserProfile& target, const ControlDeckPatch& patch)
{
    target.voiceTypeName = patch.voiceTypeName;
    target.lowMidiNote = patch.lowMidiNote;
    target.highMidiNote = patch.highMidiNote;
    target.passaggio1Midi = patch.passaggio1Midi;
    target.passaggio2Midi = patch.passaggio2Midi;
    target.guideVolume = patch.guideVolume;
    target.backingVolume = patch.backingVolume;
    target.inputGainDb = patch.inputGainDb;
    target.noiseGateDb = patch.noiseGateDb;
    target.inputChannelMode = patch.inputChannelMode;
    target.monitorDry = patch.monitorDry;
}

ControlDeck::ControlDeck(bool isStandaloneApp)
    : standaloneMode(isStandaloneApp)
{
    // --- Row 1: Exercise Transport ---
    playPauseButton.onClick = [this] { if (onPlayPause) onPlayPause(); };
    stopButton.onClick      = [this] { if (onStop) onStop(); };
    recordButton.onClick    = [this] { if (onToggleRecord) onToggleRecord(); };
    repeatKeyButton.onClick = [this] { if (onRepeatKey) onRepeatKey(); };
    keyDownButton.onClick   = [this] { if (onStepKey) onStepKey(-1); };
    keyUpButton.onClick     = [this] { if (onStepKey) onStepKey(+1); };
    prevExButton.onClick    = [this] { if (onStepExercise) onStepExercise(-1); };
    nextExButton.onClick    = [this] { if (onStepExercise) onStepExercise(+1); };
    loopToggle.onClick      = [this] { if (onLoopToggled) onLoopToggled(loopToggle.getToggleState()); };

    addAndMakeVisible(playPauseButton);
    addAndMakeVisible(stopButton);
    addAndMakeVisible(recordButton);
    addAndMakeVisible(repeatKeyButton);
    addAndMakeVisible(keyDownButton);
    addAndMakeVisible(keyUpButton);
    addAndMakeVisible(prevExButton);
    addAndMakeVisible(nextExButton);
    addAndMakeVisible(loopToggle);

    auto styleSmallLabel = [&](juce::Label& l)
    {
        l.setFont(theme::makeFont(11.0f, true));
        l.setColour(juce::Label::textColourId, theme::textSecondary);
        l.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(l);
    };

    styleSmallLabel(bpmLabel);
    bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    bpmSlider.setRange(45.0, 200.0, 1.0);
    bpmSlider.setValue(105.0, juce::dontSendNotification);
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 22);
    bpmSlider.onValueChange = [this]
    {
        if (!updatingProgrammatically && onBpmChanged)
            onBpmChanged(bpmSlider.getValue());
    };
    addAndMakeVisible(bpmSlider);

    progressTimeLabel.setFont(theme::makeFont(11.5f, true));
    progressTimeLabel.setColour(juce::Label::textColourId, theme::accentCyan);
    progressTimeLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(progressTimeLabel);

    // --- Row 2: Voice Range & Audio Settings ---
    styleSmallLabel(voiceLabel);
    voicePresetBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        const int idx = voicePresetBox.getSelectedId() - 1;
        const auto all = getVoiceTypePresets();
        if (idx >= 0 && idx < static_cast<int>(all.size()))
        {
            const auto& vp = all[static_cast<size_t>(idx)];
            currentPatch.voiceTypeName = vp.name;
            currentPatch.lowMidiNote = vp.lowMidi;
            currentPatch.highMidiNote = vp.highMidi;
            currentPatch.passaggio1Midi = vp.passaggio1Midi;
            currentPatch.passaggio2Midi = vp.passaggio2Midi;
            updatingProgrammatically = true;
            lowNoteBox.setSelectedId(currentPatch.lowMidiNote, juce::dontSendNotification);
            highNoteBox.setSelectedId(currentPatch.highMidiNote, juce::dontSendNotification);
            p1Box.setSelectedId(currentPatch.passaggio1Midi, juce::dontSendNotification);
            p2Box.setSelectedId(currentPatch.passaggio2Midi, juce::dontSendNotification);
            updatingProgrammatically = false;
            emitSettingsChange();
        }
    };
    addAndMakeVisible(voicePresetBox);

    styleSmallLabel(rangeLabel);
    populateNoteBox(lowNoteBox, 33, 72);
    populateNoteBox(highNoteBox, 48, 91);
    addAndMakeVisible(lowNoteBox);
    addAndMakeVisible(highNoteBox);

    lowNoteBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.lowMidiNote = lowNoteBox.getSelectedId();
        if (currentPatch.highMidiNote < currentPatch.lowMidiNote + 12)
            currentPatch.highMidiNote = std::min(91, currentPatch.lowMidiNote + 12);
        currentPatch.voiceTypeName = "Custom";
        updatingProgrammatically = true;
        highNoteBox.setSelectedId(currentPatch.highMidiNote, juce::dontSendNotification);
        voicePresetBox.setSelectedId(static_cast<int>(getVoiceTypePresets().size()) + 1, juce::dontSendNotification);
        updatingProgrammatically = false;
        emitSettingsChange();
    };
    highNoteBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.highMidiNote = highNoteBox.getSelectedId();
        if (currentPatch.lowMidiNote > currentPatch.highMidiNote - 12)
            currentPatch.lowMidiNote = std::max(33, currentPatch.highMidiNote - 12);
        currentPatch.voiceTypeName = "Custom";
        updatingProgrammatically = true;
        lowNoteBox.setSelectedId(currentPatch.lowMidiNote, juce::dontSendNotification);
        voicePresetBox.setSelectedId(static_cast<int>(getVoiceTypePresets().size()) + 1, juce::dontSendNotification);
        updatingProgrammatically = false;
        emitSettingsChange();
    };

    styleSmallLabel(bridgeLabel);
    populateNoteBox(p1Box, 45, 81);
    populateNoteBox(p2Box, 48, 84);
    addAndMakeVisible(p1Box);
    addAndMakeVisible(p2Box);

    p1Box.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.passaggio1Midi = p1Box.getSelectedId();
        emitSettingsChange();
    };
    p2Box.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.passaggio2Midi = p2Box.getSelectedId();
        emitSettingsChange();
    };

    styleSmallLabel(micVolLabel);
    micVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    micVolSlider.setRange(-18.0, 18.0, 0.5);
    micVolSlider.setValue(0.0, juce::dontSendNotification);
    micVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
    micVolSlider.setTextValueSuffix("dB");
    micVolSlider.onValueChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.inputGainDb = static_cast<float>(micVolSlider.getValue());
        emitSettingsChange();
    };
    addAndMakeVisible(micVolSlider);

    styleSmallLabel(volLabel);
    volSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    volSlider.setRange(0.0, 1.0, 0.01);
    volSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    volSlider.onValueChange = [this]
    {
        if (updatingProgrammatically) return;
        if (studioMode)
            currentPatch.backingVolume = static_cast<float>(volSlider.getValue());
        else
            currentPatch.guideVolume = static_cast<float>(volSlider.getValue());
        emitSettingsChange();
    };
    addAndMakeVisible(volSlider);

    styleSmallLabel(gateLabel);
    gateSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gateSlider.setRange(-60.0, -18.0, 1.0);
    gateSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 22);
    gateSlider.setTextValueSuffix("dB");
    gateSlider.onValueChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.noiseGateDb = static_cast<float>(gateSlider.getValue());
        emitSettingsChange();
    };
    addAndMakeVisible(gateSlider);

    inputChanBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.inputChannelMode = static_cast<InputChannelMode>(inputChanBox.getSelectedId() - 1);
        emitSettingsChange();
    };
    addAndMakeVisible(inputChanBox);

    monitorToggle.onClick = [this]
    {
        if (updatingProgrammatically) return;
        currentPatch.monitorDry = monitorToggle.getToggleState();
        emitSettingsChange();
    };
    if (standaloneMode)
        addAndMakeVisible(monitorToggle);

    refreshLanguage();
}

void ControlDeck::setStudioMode(bool isStudio)
{
    if (studioMode == isStudio)
        return;
    studioMode = isStudio;

    const bool showExRow = !studioMode;
    for (auto* c : std::initializer_list<juce::Component*>{
             &playPauseButton, &stopButton, &recordButton, &repeatKeyButton,
             &keyDownButton, &keyUpButton, &prevExButton, &nextExButton,
             &loopToggle, &bpmLabel, &bpmSlider, &progressTimeLabel })
    {
        c->setVisible(showExRow);
    }

    updateVolumeSliderBinding();
    resized();
    repaint();
}

void ControlDeck::updateVolumeSliderBinding()
{
    updatingProgrammatically = true;
    volLabel.setText(studioMode ? tr("song.volume") : tr("ctrl.piano"), juce::dontSendNotification);
    volSlider.setValue(studioMode ? currentPatch.backingVolume : currentPatch.guideVolume, juce::dontSendNotification);
    updatingProgrammatically = false;
}

void ControlDeck::refreshLanguage()
{
    updatingProgrammatically = true;

    stopButton.setButtonText(tr("ctrl.stop"));
    recordButton.setButtonText(tr("ctrl.rec"));
    repeatKeyButton.setButtonText(tr("ctrl.repeatKey"));
    keyDownButton.setButtonText(tr("ctrl.keyDown"));
    keyUpButton.setButtonText(tr("ctrl.keyUp"));
    prevExButton.setButtonText(tr("ctrl.prevEx"));
    nextExButton.setButtonText(tr("ctrl.nextEx"));
    loopToggle.setButtonText(tr("ctrl.loop"));
    bpmLabel.setText(tr("ctrl.bpm"), juce::dontSendNotification);
    voiceLabel.setText(tr("ctrl.voice"), juce::dontSendNotification);
    rangeLabel.setText(tr("ctrl.range"), juce::dontSendNotification);
    bridgeLabel.setText(tr("ctrl.bridge"), juce::dontSendNotification);
    micVolLabel.setText(tr("ctrl.mic"), juce::dontSendNotification);
    volLabel.setText(studioMode ? tr("song.volume") : tr("ctrl.piano"), juce::dontSendNotification);
    gateLabel.setText(tr("ctrl.gate"), juce::dontSendNotification);
    monitorToggle.setButtonText(tr("ctrl.monitor"));

    const int prevVoiceId = voicePresetBox.getSelectedId();
    voicePresetBox.clear(juce::dontSendNotification);
    const auto presets = getVoiceTypePresets();
    for (size_t i = 0; i < presets.size(); ++i)
    {
        const auto key = "voice." + presets[i].name;
        voicePresetBox.addItem(tr(key.toRawUTF8()), static_cast<int>(i) + 1);
    }
    voicePresetBox.addItem(tr("voice.Custom"), static_cast<int>(presets.size()) + 1);
    if (prevVoiceId > 0)
        voicePresetBox.setSelectedId(prevVoiceId, juce::dontSendNotification);

    const int prevInId = std::max(1, inputChanBox.getSelectedId());
    inputChanBox.clear(juce::dontSendNotification);
    inputChanBox.addItem(tr("ctrl.inLR"), 1);
    inputChanBox.addItem(tr("ctrl.inCh1"), 2);
    inputChanBox.addItem(tr("ctrl.inCh2"), 3);
    inputChanBox.setSelectedId(prevInId, juce::dontSendNotification);

    updatingProgrammatically = false;
    repaint();
}

void ControlDeck::populateNoteBox(juce::ComboBox& box, int minMidi, int maxMidi)
{
    box.clear(juce::dontSendNotification);
    for (int m = minMidi; m <= maxMidi; ++m)
        box.addItem(midiToNoteName(m), m);
}

void ControlDeck::emitSettingsChange()
{
    if (onSettingsChanged)
        onSettingsChanged(currentPatch);
}

void ControlDeck::syncFromProfile(const UserProfile& profile)
{
    updatingProgrammatically = true;
    currentPatch.voiceTypeName = profile.voiceTypeName;
    currentPatch.lowMidiNote = profile.lowMidiNote;
    currentPatch.highMidiNote = profile.highMidiNote;
    currentPatch.passaggio1Midi = profile.passaggio1Midi;
    currentPatch.passaggio2Midi = profile.passaggio2Midi;
    currentPatch.guideVolume = profile.guideVolume;
    currentPatch.backingVolume = profile.backingVolume;
    currentPatch.inputGainDb = profile.inputGainDb;
    currentPatch.noiseGateDb = profile.noiseGateDb;
    currentPatch.inputChannelMode = profile.inputChannelMode;
    currentPatch.monitorDry = profile.monitorDry;

    const auto presets = getVoiceTypePresets();
    int matchedId = static_cast<int>(presets.size()) + 1;
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (presets[i].name == profile.voiceTypeName)
        {
            matchedId = static_cast<int>(i) + 1;
            break;
        }
    }
    voicePresetBox.setSelectedId(matchedId, juce::dontSendNotification);

    lowNoteBox.setSelectedId(profile.lowMidiNote, juce::dontSendNotification);
    highNoteBox.setSelectedId(profile.highMidiNote, juce::dontSendNotification);
    p1Box.setSelectedId(profile.passaggio1Midi, juce::dontSendNotification);
    p2Box.setSelectedId(profile.passaggio2Midi, juce::dontSendNotification);

    micVolSlider.setValue(profile.inputGainDb, juce::dontSendNotification);
    volSlider.setValue(studioMode ? profile.backingVolume : profile.guideVolume, juce::dontSendNotification);
    gateSlider.setValue(profile.noiseGateDb, juce::dontSendNotification);
    inputChanBox.setSelectedId(static_cast<int>(profile.inputChannelMode) + 1, juce::dontSendNotification);
    monitorToggle.setToggleState(profile.monitorDry, juce::dontSendNotification);

    updatingProgrammatically = false;
}

void ControlDeck::updateTransportState(const SchedulerSnapshot& snap,
                                       bool isRecording,
                                       double recordingSeconds)
{
    if (studioMode)
        return;

    const bool hasQueue = (snap.mode != PracticeMode::FreeSing && snap.totalExercises > 0);
    playPauseButton.setEnabled(hasQueue);
    stopButton.setEnabled(hasQueue);
    repeatKeyButton.setEnabled(hasQueue);
    keyDownButton.setEnabled(hasQueue);
    keyUpButton.setEnabled(hasQueue);
    prevExButton.setEnabled(hasQueue && snap.totalExercises > 1);
    nextExButton.setEnabled(hasQueue && snap.totalExercises > 1);
    loopToggle.setEnabled(hasQueue && snap.mode == PracticeMode::SingleExercise);

    playPauseButton.setButtonText(snap.playing ? tr("ctrl.pause") : tr("ctrl.play"));
    playPauseButton.setToggleState(snap.playing, juce::dontSendNotification);

    recordButton.setToggleState(isRecording, juce::dontSendNotification);
    recordButton.setColour(juce::TextButton::buttonColourId, isRecording ? theme::pitchOff : theme::bgElevated);
    recordButton.setColour(juce::TextButton::buttonOnColourId, theme::pitchOff);
    recordButton.setButtonText(isRecording ? (tr("ctrl.stopRec") + " " + formatDuration(recordingSeconds)) : tr("ctrl.rec"));

    if (hasQueue && !bpmSlider.isMouseButtonDown())
    {
        updatingProgrammatically = true;
        bpmSlider.setValue(snap.currentBpm, juce::dontSendNotification);
        updatingProgrammatically = false;
    }

    if (hasQueue)
    {
        progressTimeLabel.setText(formatDuration(snap.elapsedSeconds) + " / ~" + formatDuration(snap.totalEstimatedSeconds),
                                  juce::dontSendNotification);
    }
    else
    {
        progressTimeLabel.setText(tr("ctrl.freeMode"), juce::dontSendNotification);
    }
}

void ControlDeck::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgPanel);
    g.setColour(theme::borderSubtle);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
}

void ControlDeck::resized()
{
    auto area = getLocalBounds().reduced(12, 8);

    if (!studioMode)
    {
        auto row1 = area.removeFromTop(30);
        area.removeFromTop(8);

        playPauseButton.setBounds(row1.removeFromLeft(112));
        row1.removeFromLeft(5);
        stopButton.setBounds(row1.removeFromLeft(54));
        row1.removeFromLeft(5);
        recordButton.setBounds(row1.removeFromLeft(96));
        row1.removeFromLeft(6);
        repeatKeyButton.setBounds(row1.removeFromLeft(108));
        row1.removeFromLeft(5);
        keyDownButton.setBounds(row1.removeFromLeft(52));
        row1.removeFromLeft(4);
        keyUpButton.setBounds(row1.removeFromLeft(52));
        row1.removeFromLeft(6);
        prevExButton.setBounds(row1.removeFromLeft(46));
        row1.removeFromLeft(4);
        nextExButton.setBounds(row1.removeFromLeft(46));
        row1.removeFromLeft(6);
        loopToggle.setBounds(row1.removeFromLeft(58));

        progressTimeLabel.setBounds(row1.removeFromRight(124));
        row1.removeFromRight(8);

        bpmLabel.setBounds(row1.removeFromLeft(34));
        row1.removeFromLeft(4);
        bpmSlider.setBounds(row1.removeFromLeft(std::min(190, std::max(90, row1.getWidth()))));
    }

    // Voice & Audio strip (always visible — Mic Vol sits right next to Track/Piano Vol)
    auto row2 = area.removeFromTop(28);
    voiceLabel.setBounds(row2.removeFromLeft(36));
    row2.removeFromLeft(4);
    voicePresetBox.setBounds(row2.removeFromLeft(116));
    row2.removeFromLeft(6);

    rangeLabel.setBounds(row2.removeFromLeft(38));
    row2.removeFromLeft(3);
    lowNoteBox.setBounds(row2.removeFromLeft(56));
    row2.removeFromLeft(3);
    highNoteBox.setBounds(row2.removeFromLeft(56));
    row2.removeFromLeft(6);

    bridgeLabel.setBounds(row2.removeFromLeft(36));
    row2.removeFromLeft(3);
    p1Box.setBounds(row2.removeFromLeft(54));
    row2.removeFromLeft(3);
    p2Box.setBounds(row2.removeFromLeft(54));
    row2.removeFromLeft(8);

    if (standaloneMode)
    {
        monitorToggle.setBounds(row2.removeFromRight(72));
        row2.removeFromRight(5);
    }
    inputChanBox.setBounds(row2.removeFromRight(78));
    row2.removeFromRight(6);

    // Split remaining width cleanly across Gate, Mic Vol, and Track/Piano Vol
    const int rem = std::max(240, row2.getWidth());
    const int gateW = std::max(84, (rem * 32) / 100 - 34);
    const int micW  = std::max(84, (rem * 34) / 100 - 30);

    gateLabel.setBounds(row2.removeFromLeft(32));
    row2.removeFromLeft(2);
    gateSlider.setBounds(row2.removeFromLeft(gateW));
    row2.removeFromLeft(6);

    micVolLabel.setBounds(row2.removeFromLeft(28));
    row2.removeFromLeft(2);
    micVolSlider.setBounds(row2.removeFromLeft(micW));
    row2.removeFromLeft(6);

    volLabel.setBounds(row2.removeFromLeft(56));
    row2.removeFromLeft(3);
    volSlider.setBounds(row2);
}

} // namespace vt
