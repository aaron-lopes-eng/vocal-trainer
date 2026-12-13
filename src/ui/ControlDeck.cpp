#include "ControlDeck.h"
#include "Theme.h"
#include "../model/Localization.h"

namespace vt
{

ControlDeck::ControlDeck(bool isStandaloneApp)
    : standaloneMode(isStandaloneApp)
{
    // --- Row 1: Transport ---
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

    // --- Row 2: Voice & Audio ---
    styleSmallLabel(voiceLabel);
    const auto presets = getVoiceTypePresets();
    for (size_t i = 0; i < presets.size(); ++i)
        voicePresetBox.addItem(presets[i].name, static_cast<int>(i) + 1);
    voicePresetBox.addItem("Custom", static_cast<int>(presets.size()) + 1);
    voicePresetBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        const int idx = voicePresetBox.getSelectedId() - 1;
        const auto all = getVoiceTypePresets();
        if (idx >= 0 && idx < static_cast<int>(all.size()))
        {
            const auto& vp = all[static_cast<size_t>(idx)];
            currentProfile.voiceTypeName = vp.name;
            currentProfile.lowMidiNote = vp.lowMidi;
            currentProfile.highMidiNote = vp.highMidi;
            currentProfile.passaggio1Midi = vp.passaggio1Midi;
            currentProfile.passaggio2Midi = vp.passaggio2Midi;
            syncFromProfile(currentProfile);
            emitProfileChange();
        }
    };
    addAndMakeVisible(voicePresetBox);

    styleSmallLabel(rangeLabel);
    populateNoteBox(lowNoteBox, 33, 72);  // A1 .. C5
    populateNoteBox(highNoteBox, 48, 91); // C3 .. G6
    addAndMakeVisible(lowNoteBox);
    addAndMakeVisible(highNoteBox);

    lowNoteBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.lowMidiNote = lowNoteBox.getSelectedId();
        if (currentProfile.highMidiNote < currentProfile.lowMidiNote + 12)
            currentProfile.highMidiNote = std::min(91, currentProfile.lowMidiNote + 12);
        currentProfile.voiceTypeName = "Custom";
        syncFromProfile(currentProfile);
        emitProfileChange();
    };
    highNoteBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.highMidiNote = highNoteBox.getSelectedId();
        if (currentProfile.lowMidiNote > currentProfile.highMidiNote - 12)
            currentProfile.lowMidiNote = std::max(33, currentProfile.highMidiNote - 12);
        currentProfile.voiceTypeName = "Custom";
        syncFromProfile(currentProfile);
        emitProfileChange();
    };

    styleSmallLabel(bridgeLabel);
    populateNoteBox(p1Box, 45, 81);
    populateNoteBox(p2Box, 48, 84);
    addAndMakeVisible(p1Box);
    addAndMakeVisible(p2Box);

    p1Box.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.passaggio1Midi = p1Box.getSelectedId();
        emitProfileChange();
    };
    p2Box.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.passaggio2Midi = p2Box.getSelectedId();
        emitProfileChange();
    };

    styleSmallLabel(pianoVolLabel);
    pianoVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    pianoVolSlider.setRange(0.0, 1.0, 0.01);
    pianoVolSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    pianoVolSlider.onValueChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.guideVolume = static_cast<float>(pianoVolSlider.getValue());
        emitProfileChange();
    };
    addAndMakeVisible(pianoVolSlider);

    styleSmallLabel(gateLabel);
    gateSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gateSlider.setRange(-60.0, -18.0, 1.0);
    gateSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 22);
    gateSlider.setTextValueSuffix("dB");
    gateSlider.onValueChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.noiseGateDb = static_cast<float>(gateSlider.getValue());
        emitProfileChange();
    };
    addAndMakeVisible(gateSlider);

    inputChanBox.addItem("In: L+R", 1);
    inputChanBox.addItem("In: Ch 1", 2);
    inputChanBox.addItem("In: Ch 2", 3);
    inputChanBox.onChange = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.inputChannelMode = static_cast<InputChannelMode>(inputChanBox.getSelectedId() - 1);
        emitProfileChange();
    };
    addAndMakeVisible(inputChanBox);

    monitorToggle.onClick = [this]
    {
        if (updatingProgrammatically) return;
        currentProfile.monitorDry = monitorToggle.getToggleState();
        emitProfileChange();
    };
    if (standaloneMode)
        addAndMakeVisible(monitorToggle);

    refreshLanguage();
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
    pianoVolLabel.setText(tr("ctrl.piano"), juce::dontSendNotification);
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

void ControlDeck::emitProfileChange()
{
    if (onProfileChanged)
        onProfileChanged(currentProfile);
}

void ControlDeck::syncFromProfile(const UserProfile& profile)
{
    updatingProgrammatically = true;
    currentProfile = profile;

    const auto presets = getVoiceTypePresets();
    int matchedId = static_cast<int>(presets.size()) + 1; // Custom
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

    pianoVolSlider.setValue(profile.guideVolume, juce::dontSendNotification);
    gateSlider.setValue(profile.noiseGateDb, juce::dontSendNotification);
    inputChanBox.setSelectedId(static_cast<int>(profile.inputChannelMode) + 1, juce::dontSendNotification);
    monitorToggle.setToggleState(profile.monitorDry, juce::dontSendNotification);

    updatingProgrammatically = false;
}

void ControlDeck::updateTransportState(const SchedulerSnapshot& snap,
                                       bool studioModeActive,
                                       const BackingTrackSnapshot& songSnap,
                                       bool isRecording,
                                       double recordingSeconds)
{
    const bool hasQueue = (!studioModeActive && snap.mode != PracticeMode::FreeSing && snap.totalExercises > 0);
    const bool hasSong  = (studioModeActive && songSnap.loaded);
    const bool canPlay  = hasQueue || hasSong;
    const bool isPlaying = hasSong ? songSnap.playing : snap.playing;

    playPauseButton.setEnabled(canPlay);
    stopButton.setEnabled(canPlay);
    repeatKeyButton.setEnabled(hasQueue);
    keyDownButton.setEnabled(hasQueue);
    keyUpButton.setEnabled(hasQueue);
    prevExButton.setEnabled(hasQueue && snap.totalExercises > 1);
    nextExButton.setEnabled(hasQueue && snap.totalExercises > 1);
    loopToggle.setEnabled(hasQueue && snap.mode == PracticeMode::SingleExercise);

    playPauseButton.setButtonText(isPlaying ? tr("ctrl.pause") : tr("ctrl.play"));
    playPauseButton.setToggleState(isPlaying, juce::dontSendNotification);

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

    if (hasSong)
    {
        progressTimeLabel.setText(formatDuration(songSnap.positionSeconds) + " / " + formatDuration(songSnap.durationSeconds),
                                  juce::dontSendNotification);
    }
    else if (hasQueue)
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
    auto row1 = area.removeFromTop(30);
    area.removeFromTop(8);
    auto row2 = area.removeFromTop(28);

    // Row 1 layout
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

    bpmLabel.setBounds(row1.removeFromLeft(36));
    row1.removeFromLeft(4);
    bpmSlider.setBounds(row1.removeFromLeft(std::min(190, std::max(100, row1.getWidth()))));

    // Row 2 layout
    voiceLabel.setBounds(row2.removeFromLeft(40));
    row2.removeFromLeft(4);
    voicePresetBox.setBounds(row2.removeFromLeft(128));
    row2.removeFromLeft(8);

    rangeLabel.setBounds(row2.removeFromLeft(42));
    row2.removeFromLeft(4);
    lowNoteBox.setBounds(row2.removeFromLeft(64));
    row2.removeFromLeft(4);
    highNoteBox.setBounds(row2.removeFromLeft(64));
    row2.removeFromLeft(8);

    bridgeLabel.setBounds(row2.removeFromLeft(40));
    row2.removeFromLeft(4);
    p1Box.setBounds(row2.removeFromLeft(62));
    row2.removeFromLeft(4);
    p2Box.setBounds(row2.removeFromLeft(62));
    row2.removeFromLeft(10);

    if (standaloneMode)
    {
        monitorToggle.setBounds(row2.removeFromRight(76));
        row2.removeFromRight(6);
    }
    inputChanBox.setBounds(row2.removeFromRight(82));
    row2.removeFromRight(8);

    gateLabel.setBounds(row2.removeFromLeft(36));
    row2.removeFromLeft(4);
    const int remainingW = std::max(120, row2.getWidth());
    const int gateW = std::min(145, remainingW / 2);
    gateSlider.setBounds(row2.removeFromLeft(gateW));
    row2.removeFromLeft(8);

    pianoVolLabel.setBounds(row2.removeFromLeft(38));
    row2.removeFromLeft(4);
    pianoVolSlider.setBounds(row2);
}

} // namespace vt
