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
    sidebar = std::make_unique<RoutineSidebar>(processor.getLibrary(),
                                               processor.getBackingPlayer(),
                                               processor.getTakePlayer());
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

    // Wire PitchGraph
    pitchGraph->onPianoKeyTriggered = [this](int midiNote, bool isNoteOn)
    {
        processor.triggerPreviewNote(midiNote, isNoteOn);
    };
    pitchGraph->onResetMetricsClicked = [this]
    {
        vocalMetrics.resetSession();
    };

    // Wire RoutineSidebar
    sidebar->onRoutineSelected = [this](const juce::String& routineId)
    {
        songModeActive = false;
        processor.getBackingPlayer().pause();
        processor.stopPlayback();
        pitchGraph->setScaleHighlight(-1, false);
        if (const auto* r = processor.getLibrary().findRoutine(routineId))
        {
            processor.getLibrary().getProfile().lastSelectedRoutineId = routineId;
            processor.getLibrary().saveDefault();
            processor.getScheduler().loadRoutine(*r, processor.getLibrary().getExercises());
            vocalMetrics.resetSession();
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
        songModeActive = false;
        processor.getBackingPlayer().pause();
        processor.stopPlayback();
        pitchGraph->setScaleHighlight(-1, false);
        if (const auto* ex = processor.getLibrary().findExercise(exerciseId))
        {
            processor.getScheduler().loadSingleExercise(*ex);
            vocalMetrics.resetSession();
            pitchGraph->clearTrace();
        }
    };

    sidebar->onSongModeSelected = [this]
    {
        songModeActive = true;
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        vocalMetrics.resetSession();
        pitchGraph->clearTrace();
    };

    sidebar->onFreeSingSelected = [this]
    {
        songModeActive = false;
        processor.getBackingPlayer().pause();
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        pitchGraph->setScaleHighlight(-1, false);
        vocalMetrics.resetSession();
        pitchGraph->clearTrace();
    };

    sidebar->onOpenCustomEditor = [this]
    {
        if (!editorOverlayOpen)
            toggleCustomEditor();
    };

    // Wire SongPracticePanel
    sidebar->getSongPanel().onScaleHighlightChanged = [this](int rootPc, bool isMinor)
    {
        pitchGraph->setScaleHighlight(rootPc, isMinor);
    };
    sidebar->getSongPanel().onSongLoadedAndActivated = [this]
    {
        songModeActive = true;
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        vocalMetrics.resetSession();
        pitchGraph->clearTrace();
    };

    // Wire TakesPanel
    sidebar->getTakesPanel().onTakePitchOverlayChanged = [this](const std::vector<RecordedPitchPoint>& pts, bool isGhost)
    {
        pitchGraph->setTakeOverlay(pts, isGhost);
    };

    // Wire ControlDeck
    controlDeck->onPlayPause = [this]
    {
        if (songModeActive)
            processor.getBackingPlayer().togglePlayPause();
        else
            processor.getScheduler().togglePlayPause();
    };
    controlDeck->onStop = [this]
    {
        if (songModeActive)
            processor.getBackingPlayer().stop();
        else
            processor.stopPlayback();
    };
    controlDeck->onToggleRecord = [this] { toggleTakeRecording(); };
    controlDeck->onRepeatKey    = [this] { processor.repeatCurrentKey(); };
    controlDeck->onStepKey      = [this](int delta) { processor.stepKeyDelta(delta); };
    controlDeck->onStepExercise = [this](int delta) { processor.stepExerciseDelta(delta); };
    controlDeck->onBpmChanged   = [this](double bpm) { processor.getScheduler().setBpm(bpm); };
    controlDeck->onLoopToggled  = [this](bool loop) { processor.getScheduler().setLoopSingleExercise(loop); };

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
    setResizeLimits(980, 650, 2560, 1440);
    setSize(1300, 800);

    // Unmute JUCE standalone input by default so mic pitch detection works immediately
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
    if (processor.getTakeRecorder().isRecording())
        toggleTakeRecording();
    setLookAndFeel(nullptr);
}

void VocalTrainerEditor::toggleCustomEditor()
{
    editorOverlayOpen = !editorOverlayOpen;
    if (editorOverlayOpen)
    {
        processor.getScheduler().pause();
        processor.getBackingPlayer().pause();
        exerciseEditor->refresh();
    }
    exerciseEditor->setVisible(editorOverlayOpen);
    topBar->setEditorToggleState(editorOverlayOpen);
    resized();
}

void VocalTrainerEditor::toggleTakeRecording()
{
    auto& rec = processor.getTakeRecorder();
    if (rec.isRecording())
    {
        const auto m = vocalMetrics.getSnapshot();
        const auto meta = rec.stopRecording(m.inTunePercent, m.avgBiasCents);
        if (meta.wavFilePath.isNotEmpty() && meta.durationSeconds > 0.2)
        {
            TakeItem item;
            item.id = meta.id;
            item.name = meta.name;
            item.contextLabel = meta.contextLabel;
            item.wavFilePath = meta.wavFilePath;
            item.durationSeconds = meta.durationSeconds;
            item.inTunePercent = meta.inTunePercent;
            item.avgBiasCents = meta.avgBiasCents;
            item.createdIso = meta.createdIso;
            processor.getLibrary().addTake(item);
            processor.getLibrary().saveDefault();
            sidebar->getTakesPanel().refreshTakesList();
        }
    }
    else
    {
        juce::String context = "Free Sing";
        if (songModeActive)
        {
            const auto s = processor.getBackingPlayer().getSnapshot();
            context = s.loaded ? s.title : "Song Practice";
        }
        else
        {
            const auto sched = processor.getScheduler().getSnapshot(0.1, 0.1);
            if (sched.exerciseName.isNotEmpty())
                context = sched.exerciseName;
        }
        vocalMetrics.resetSession();
        rec.startRecording(processor.getCurrentSampleRate(), context);
    }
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
    const BackingTrackSnapshot songSnap = processor.getBackingPlayer().getSnapshot();
    const BackingTrackSnapshot takeSnap = processor.getTakePlayer().getSnapshot();
    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001 - startTimeSeconds;

    // Update vocal metrics & record synced pitch sample when recording
    const bool hasTarget = sched.hasActiveTarget && !songModeActive;
    vocalMetrics.pushMeasurement(nowSec, pitch, hasTarget, sched.activeTargetMidi);
    if (processor.getTakeRecorder().isRecording())
    {
        const double centsErr = hasTarget ? (pitch.midiNote - sched.activeTargetMidi) * 100.0 : pitch.centsOff;
        processor.getTakeRecorder().appendPitchSample(pitch.midiNote, centsErr, pitch.voiced);
    }

    topBar->updateReadout(pitch,
                          processor.getInputPeakLevel(),
                          processor.getLibrary().getProfile().noiseGateDb,
                          sched,
                          songModeActive);
    controlDeck->updateTransportState(sched,
                                      processor.getTakeRecorder().isRecording(),
                                      processor.getTakeRecorder().getRecordingDurationSeconds());
    sidebar->updateActiveState(sched, songSnap, takeSnap);

    if (!editorOverlayOpen)
    {
        pitchGraph->setMetrics(vocalMetrics.getSnapshot());
        pitchGraph->setSongModeStatus(songModeActive, songSnap);
        pitchGraph->updateTakePlaybackPosition(takeSnap.playing, takeSnap.positionSeconds);
        pitchGraph->pushFrame(nowSec, pitch, sched);
    }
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
        if (songModeActive)
            processor.getBackingPlayer().togglePlayPause();
        else
            processor.getScheduler().togglePlayPause();
        return true;
    }
    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        if (!songModeActive)
            processor.repeatCurrentKey();
        return true;
    }
    if (key.getTextCharacter() == '[')
    {
        if (!songModeActive)
            processor.stepKeyDelta(-1);
        return true;
    }
    if (key.getTextCharacter() == ']')
    {
        if (!songModeActive)
            processor.stepKeyDelta(+1);
        return true;
    }

    return false;
}

// ----- Global Drag & Drop (drop backing track or YouTube URL anywhere) -----

bool VocalTrainerEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    return sidebar->getSongPanel().isInterestedInFileDrag(files);
}

void VocalTrainerEditor::filesDropped(const juce::StringArray& files, int x, int y)
{
    if (editorOverlayOpen)
        toggleCustomEditor();
    sidebar->selectSongsTab();
    sidebar->getSongPanel().filesDropped(files, x, y);
}

bool VocalTrainerEditor::isInterestedInTextDrag(const juce::String& text)
{
    return YouTubeAudioImporter::isValidYouTubeUrl(text);
}

void VocalTrainerEditor::textDropped(const juce::String& text, int x, int y)
{
    if (editorOverlayOpen)
        toggleCustomEditor();
    sidebar->selectSongsTab();
    sidebar->getSongPanel().textDropped(text, x, y);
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
        sidebar->setBounds(area.removeFromLeft(292));
        pitchGraph->setBounds(area);
    }
}

} // namespace vt
