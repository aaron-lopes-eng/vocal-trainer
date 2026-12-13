#include "VocalTrainerEditor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include <algorithm>

namespace vt
{

VocalTrainerEditor::VocalTrainerEditor(VocalTrainerProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor(proc),
      isStandalone(proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
{
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    rollingRing.assign(pitchDetector.getWindowSize(), 0.0f);
    tempReadBuf.resize(4096, 0.0f);
    preparedSampleRate = processor.getCurrentSampleRate();
    pitchDetector.prepare(preparedSampleRate);
    pitchDetector.setNoiseGateDb(processor.getLibrary().getProfile().noiseGateDb);
    startTimeSeconds = juce::Time::getMillisecondCounterHiRes() * 0.001;

    topBar = std::make_unique<TopMeterBar>(isStandalone);
    sidebar = std::make_unique<RoutineSidebar>(processor.getLibrary());
    pitchGraph = std::make_unique<PitchGraphComponent>();
    controlDeck = std::make_unique<ControlDeck>(isStandalone);
    exerciseEditor = std::make_unique<ExerciseEditorComponent>(processor.getLibrary());

    pitchGraph->setUserProfile(processor.getLibrary().getProfile());
    controlDeck->syncFromProfile(processor.getLibrary().getProfile());

    // Wire TopMeterBar
    topBar->onAudioSettingsClicked = [this] { openStandaloneAudioSettings(); };
    topBar->onToggleEditorClicked = [this] { toggleCustomEditor(); };
    topBar->onLanguageChanged = [this](Language newPref) { applyLanguageChange(newPref); };
    topBar->syncLanguage(processor.getLibrary().getProfile().language);

    // Wire PitchGraph interactive piano preview
    pitchGraph->onPianoKeyTriggered = [this](int midiNote, bool isNoteOn)
    {
        processor.triggerPreviewNote(midiNote, isNoteOn);
    };

    // Wire RoutineSidebar
    sidebar->onRoutineSelected = [this](const juce::String& routineId)
    {
        processor.stopPlayback();
        if (const auto* r = processor.getLibrary().findRoutine(routineId))
        {
            processor.getLibrary().getProfile().lastSelectedRoutineId = routineId;
            processor.getLibrary().saveDefault();
            processor.getScheduler().loadRoutine(*r, processor.getLibrary().getExercises());
            pitchGraph->clearTrace();
        }
    };

    sidebar->onRoutineStepClicked = [this](int stepIndex)
    {
        const auto snap = processor.getScheduler().getSnapshot(0.5, 0.5);
        if (snap.mode == PracticeMode::Routine && stepIndex >= 0 && stepIndex < snap.totalExercises)
        {
            const int delta = stepIndex - snap.exerciseIndex;
            if (delta != 0)
                processor.stepExerciseDelta(delta);
            else
                processor.repeatCurrentKey();
        }
    };

    sidebar->onExerciseSelected = [this](const juce::String& exerciseId)
    {
        processor.stopPlayback();
        if (const auto* ex = processor.getLibrary().findExercise(exerciseId))
        {
            processor.getScheduler().loadSingleExercise(*ex);
            pitchGraph->clearTrace();
        }
    };

    sidebar->onFreeSingSelected = [this]
    {
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        pitchGraph->clearTrace();
    };

    sidebar->onOpenCustomEditor = [this]
    {
        if (!editorOverlayOpen)
            toggleCustomEditor();
    };

    // Wire ControlDeck
    controlDeck->onPlayPause = [this] { processor.getScheduler().togglePlayPause(); };
    controlDeck->onStop      = [this] { processor.stopPlayback(); };
    controlDeck->onRepeatKey = [this] { processor.repeatCurrentKey(); };
    controlDeck->onStepKey   = [this](int delta) { processor.stepKeyDelta(delta); };
    controlDeck->onStepExercise = [this](int delta) { processor.stepExerciseDelta(delta); };
    controlDeck->onBpmChanged = [this](double bpm) { processor.getScheduler().setBpm(bpm); };
    controlDeck->onLoopToggled = [this](bool loop) { processor.getScheduler().setLoopSingleExercise(loop); };

    controlDeck->onProfileChanged = [this](const UserProfile& updated)
    {
        processor.getLibrary().setProfile(updated);
        processor.applyProfileSettings();
        processor.getLibrary().saveDefault();
        pitchDetector.setNoiseGateDb(updated.noiseGateDb);
        pitchGraph->setUserProfile(updated);
        sidebar->refreshFromLibrary();
    };

    // Wire Custom Exercise/Routine Editor
    exerciseEditor->onLibraryChanged = [this]
    {
        sidebar->refreshFromLibrary();
        reloadActiveSelection();
    };
    exerciseEditor->onCloseRequested = [this]
    {
        if (editorOverlayOpen)
            toggleCustomEditor();
    };
    exerciseEditor->setVisible(false);

    addAndMakeVisible(*topBar);
    addAndMakeVisible(*sidebar);
    addAndMakeVisible(*pitchGraph);
    addAndMakeVisible(*controlDeck);
    addChildComponent(*exerciseEditor);

    setResizable(true, true);
    setResizeLimits(960, 640, 2560, 1440);
    setSize(1280, 780);

    // JUCE's StandalonePluginHolder defaults "Mute audio input" to ON, which blocks
    // mic capture before our pitch detector ever sees audio. Since VocalTrainer already
    // mutes dry speaker output by default (monitorDry = false), unmute input on launch.
    if (isStandalone)
    {
        auto unmuteStandaloneInput = []
        {
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
            {
                if (static_cast<bool>(holder->getMuteInputValue().getValue()))
                {
                    holder->getMuteInputValue().setValue(false);
                    holder->saveAudioDeviceState();
                }
            }
        };
        unmuteStandaloneInput();
        juce::MessageManager::callAsync(unmuteStandaloneInput);
    }

    startTimerHz(60);
}

VocalTrainerEditor::~VocalTrainerEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void VocalTrainerEditor::toggleCustomEditor()
{
    editorOverlayOpen = !editorOverlayOpen;
    if (editorOverlayOpen)
    {
        processor.getScheduler().pause();
        exerciseEditor->refresh();
    }
    exerciseEditor->setVisible(editorOverlayOpen);
    topBar->setEditorToggleState(editorOverlayOpen);
    resized();
}

void VocalTrainerEditor::openStandaloneAudioSettings()
{
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        holder->showAudioSettingsDialog();
}

void VocalTrainerEditor::applyLanguageChange(Language newPref)
{
    processor.getLibrary().getProfile().language = newPref;
    processor.applyProfileSettings();
    processor.getLibrary().saveDefault();

    topBar->refreshLanguage();
    sidebar->refreshLanguage();
    controlDeck->refreshLanguage();
    controlDeck->syncFromProfile(processor.getLibrary().getProfile());
    exerciseEditor->refreshLanguage();
    pitchGraph->refreshLanguage();
    reloadActiveSelection();
}

void VocalTrainerEditor::reloadActiveSelection()
{
    const auto snap = processor.getScheduler().getSnapshot(0.1, 0.1);
    if (snap.mode == PracticeMode::Routine)
    {
        const auto& rid = processor.getLibrary().getProfile().lastSelectedRoutineId;
        if (const auto* r = processor.getLibrary().findRoutine(rid))
            processor.getScheduler().loadRoutine(*r, processor.getLibrary().getExercises());
    }
}

void VocalTrainerEditor::timerCallback()
{
    const double sr = processor.getCurrentSampleRate();
    if (std::abs(sr - preparedSampleRate) > 1.0 && sr > 8000.0)
    {
        preparedSampleRate = sr;
        pitchDetector.prepare(sr);
    }

    // Drain newly captured dry mic samples into rolling analysis window
    const int nRead = processor.readAnalysisSamples(tempReadBuf.data(), static_cast<int>(tempReadBuf.size()));
    if (nRead > 0)
    {
        const size_t win = rollingRing.size();
        if (static_cast<size_t>(nRead) >= win)
        {
            std::copy_n(tempReadBuf.data() + (nRead - static_cast<int>(win)), win, rollingRing.data());
        }
        else
        {
            const size_t keep = win - static_cast<size_t>(nRead);
            std::memmove(rollingRing.data(), rollingRing.data() + nRead, keep * sizeof(float));
            std::copy_n(tempReadBuf.data(), static_cast<size_t>(nRead), rollingRing.data() + keep);
        }
    }

    const PitchResult pitch = pitchDetector.processBlock(rollingRing.data(), rollingRing.size());
    const auto [pastSec, futureSec] = pitchGraph->getRequiredSnapshotWindow();
    const SchedulerSnapshot sched = processor.getScheduler().getSnapshot(pastSec, futureSec);
    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001 - startTimeSeconds;

    topBar->updateReadout(pitch,
                          processor.getInputPeakLevel(),
                          processor.getLibrary().getProfile().noiseGateDb,
                          sched);
    controlDeck->updateTransportState(sched);
    sidebar->updateActiveState(sched);

    if (!editorOverlayOpen)
        pitchGraph->pushFrame(nowSec, pitch, sched);
}

bool VocalTrainerEditor::keyPressed(const juce::KeyPress& key)
{
    if (editorOverlayOpen)
    {
        if (key == juce::KeyPress::escapeKey)
        {
            toggleCustomEditor();
            return true;
        }
        return false;
    }

    if (key == juce::KeyPress::spaceKey)
    {
        processor.getScheduler().togglePlayPause();
        return true;
    }
    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        processor.repeatCurrentKey();
        return true;
    }
    if (key.getTextCharacter() == '[')
    {
        processor.stepKeyDelta(-1);
        return true;
    }
    if (key.getTextCharacter() == ']')
    {
        processor.stepKeyDelta(+1);
        return true;
    }

    return false;
}

void VocalTrainerEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgDeep);
}

void VocalTrainerEditor::resized()
{
    auto area = getLocalBounds();
    topBar->setBounds(area.removeFromTop(64));
    controlDeck->setBounds(area.removeFromBottom(82));

    if (editorOverlayOpen)
    {
        exerciseEditor->setBounds(area);
    }
    else
    {
        sidebar->setBounds(area.removeFromLeft(272));
        pitchGraph->setBounds(area);
    }
}

} // namespace vt
