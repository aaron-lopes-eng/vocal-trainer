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
    lastTimerWallSec = startTimeSeconds;
    graphTimeSec = 0.0;

    topBar = std::make_unique<TopMeterBar>(isStandalone);
    sidebar = std::make_unique<RoutineSidebar>(processor.getLibrary(),
                                               processor.getBackingPlayer(),
                                               processor.getTakePlayer());
    pitchGraph = std::make_unique<PitchGraphComponent>();
    songTransportBar = std::make_unique<SongTransportBar>();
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
    pitchGraph->onResetMetricsClicked = [this] { vocalMetrics.resetSession(); };
    pitchGraph->onClearRollClicked = [this]
    {
        stopTakePlayback();
        activePinnedTake = TakeItem{};
        vocalMetrics.resetSession();
    };
    pitchGraph->onTimelineClickPlay = [this](double targetSec, bool isPinnedTake)
    {
        if (isPinnedTake && activePinnedTake.wavFilePath.isNotEmpty())
        {
            const bool wantBacking = sidebar->getStudioPanel().isWithBackingEnabled();
            playTake(activePinnedTake, wantBacking, targetSec);
        }
        else if (!isPinnedTake && processor.getBackingPlayer().getSnapshot().loaded)
        {
            stopTakePlayback();
            processor.getBackingPlayer().setPositionSeconds(targetSec);
            processor.getBackingPlayer().play();
        }
    };

    // Wire RoutineSidebar (always clears piano roll cleanly when switching tabs!)
    sidebar->onRoutineSelected = [this](const juce::String& routineId)
    {
        studioModeActive = false;
        controlDeck->setStudioMode(false);
        stopTakePlayback();
        processor.getBackingPlayer().pause();
        processor.stopPlayback();
        pitchGraph->setScaleHighlight(-1, false);
        pitchGraph->clearPinnedTake();
        if (const auto* r = processor.getLibrary().findRoutine(routineId))
        {
            processor.getLibrary().getProfile().lastSelectedRoutineId = routineId;
            processor.getLibrary().saveDefault();
            processor.getScheduler().loadRoutine(*r, processor.getLibrary().getExercises());
            vocalMetrics.resetSession();
            pitchGraph->clearTrace();
        }
        resized();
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
        studioModeActive = false;
        controlDeck->setStudioMode(false);
        stopTakePlayback();
        processor.getBackingPlayer().pause();
        processor.stopPlayback();
        pitchGraph->setScaleHighlight(-1, false);
        pitchGraph->clearPinnedTake();
        if (const auto* ex = processor.getLibrary().findExercise(exerciseId))
        {
            processor.getScheduler().loadSingleExercise(*ex);
            vocalMetrics.resetSession();
            pitchGraph->clearTrace();
        }
        resized();
    };

    sidebar->onStudioModeSelected = [this]
    {
        studioModeActive = true;
        controlDeck->setStudioMode(true);
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        vocalMetrics.resetSession();
        pitchGraph->clearTrace();
        resized();
    };

    sidebar->onOpenCustomEditor = [this]
    {
        if (!editorOverlayOpen)
            toggleCustomEditor();
    };

    // Wire unified Studio panel (Songs + Takes + Notes + Free Sing)
    auto& studio = sidebar->getStudioPanel();
    studio.onScaleHighlightChanged = [this](int rootPc, bool isMinor)
    {
        pitchGraph->setScaleHighlight(rootPc, isMinor);
    };
    studio.onSongLoadedAndActivated = [this]
    {
        studioModeActive = true;
        controlDeck->setStudioMode(true);
        stopTakePlayback();
        processor.stopPlayback();
        processor.getScheduler().loadFreeSing();
        vocalMetrics.resetSession();
        pitchGraph->clearTrace();
        resized();
    };
    studio.onTakePitchOverlayChanged = [this](const std::vector<RecordedPitchPoint>& pts, bool isGhost)
    {
        pitchGraph->setTakeOverlay(pts, isGhost);
    };
    studio.onTakeSelectedForPreview = [this](const TakeItem& take)
    {
        activePinnedTake = take;
        auto pts = TakeRecorder::loadPitchTrace(TakeRecorder::getPitchFileForWav(juce::File(take.wavFilePath)));
        const double songOffset = take.backingFilePath.isNotEmpty() ? take.backingStartSeconds : 0.0;
        pitchGraph->setPinnedTake(take.name, pts, songOffset, take.durationSeconds);
    };
    studio.onPlayTakeRequested = [this](const TakeItem& take, bool withBacking)
    {
        activePinnedTake = take;
        playTake(take, withBacking, 0.0);
    };
    studio.onStopTakeRequested = [this] { stopTakePlayback(); };

    // Wire full-width SongTransportBar (keeps backing track, recorded take, and piano roll in sync!)
    songTransportBar->onRestart = [this] { seekBackingAndSyncTake(0.0); };
    songTransportBar->onSkip    = [this](double delta)
    {
        const auto s = processor.getBackingPlayer().getSnapshot();
        seekBackingAndSyncTake(s.positionSeconds + delta);
    };
    songTransportBar->onPlayPause = [this] { toggleStudioPlayPause(); };
    songTransportBar->onStop = [this]
    {
        if (processor.getTakeRecorder().isRecording() && recordingWithBacking)
            toggleTakeRecording(true);
        else
        {
            stopTakePlayback();
            processor.getBackingPlayer().stop();
        }
    };
    songTransportBar->onToggleRecWithTrack = [this] { toggleTakeRecording(true); };
    songTransportBar->onSeek = [this](double sec) { seekBackingAndSyncTake(sec); };
    songTransportBar->onSetA = [this]
    {
        const auto s = processor.getBackingPlayer().getSnapshot();
        processor.getBackingPlayer().setLoopA(s.positionSeconds);
    };
    songTransportBar->onSetB = [this]
    {
        const auto s = processor.getBackingPlayer().getSnapshot();
        processor.getBackingPlayer().setLoopB(s.positionSeconds);
        processor.getBackingPlayer().setLoopEnabled(true);
    };
    songTransportBar->onLoopToggled = [this](bool en) { processor.getBackingPlayer().setLoopEnabled(en); };
    songTransportBar->onClearLoop   = [this] { processor.getBackingPlayer().clearLoop(); };
    songTransportBar->onToggleMute  = [this] { processor.getBackingPlayer().toggleMuted(); };

    // Wire ControlDeck
    controlDeck->onPlayPause = [this]
    {
        if (studioModeActive)
        {
            toggleStudioPlayPause();
        }
        else
        {
            processor.getScheduler().togglePlayPause();
        }
    };
    controlDeck->onStop = [this]
    {
        if (studioModeActive)
        {
            if (processor.getTakeRecorder().isRecording() && recordingWithBacking)
                toggleTakeRecording(true);
            else
            {
                stopTakePlayback();
                processor.getBackingPlayer().stop();
            }
        }
        else
        {
            processor.stopPlayback();
        }
    };
    controlDeck->onToggleRecord = [this]
    {
        // In Studio mode with a loaded song, Rec also starts/syncs the backing track!
        const bool withTrack = studioModeActive && processor.getBackingPlayer().getSnapshot().loaded;
        toggleTakeRecording(withTrack);
    };
    controlDeck->onRepeatKey    = [this] { processor.repeatCurrentKey(); };
    controlDeck->onStepKey      = [this](int delta) { processor.stepKeyDelta(delta); };
    controlDeck->onStepExercise = [this](int delta) { processor.stepExerciseDelta(delta); };
    controlDeck->onBpmChanged   = [this](double bpm) { processor.getScheduler().setBpm(bpm); };
    controlDeck->onLoopToggled  = [this](bool loop) { processor.getScheduler().setLoopSingleExercise(loop); };

    controlDeck->onSettingsChanged = [this](const ControlDeckPatch& patch)
    {
        applyControlDeckPatch(processor.getLibrary().getProfile(), patch);
        processor.applyProfileSettings();
        processor.getLibrary().saveDefault();
        pitchDetector.setNoiseGateDb(patch.noiseGateDb);
        pitchGraph->setUserProfile(processor.getLibrary().getProfile());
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
    addChildComponent(*songTransportBar);
    addAndMakeVisible(*controlDeck);
    addChildComponent(*exerciseEditor);

    setResizable(true, true);
    setResizeLimits(980, 660, 2560, 1440);
    setSize(1320, 820);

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
        toggleTakeRecording(false);
    setLookAndFeel(nullptr);
}

void VocalTrainerEditor::toggleCustomEditor()
{
    editorOverlayOpen = !editorOverlayOpen;
    if (editorOverlayOpen)
    {
        processor.getScheduler().pause();
        processor.getBackingPlayer().pause();
        stopTakePlayback();
        exerciseEditor->refresh();
    }
    exerciseEditor->setVisible(editorOverlayOpen);
    topBar->setEditorToggleState(editorOverlayOpen);
    resized();
}

void VocalTrainerEditor::toggleTakeRecording(bool withBackingTrack)
{
    auto& rec = processor.getTakeRecorder();
    if (rec.isRecording())
    {
        if (recordingWithBacking)
            processor.getBackingPlayer().pause();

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

            if (recordingWithBacking && recBackingFilePath.isNotEmpty())
            {
                item.backingFilePath = recBackingFilePath;
                item.backingStartSeconds = recBackingStartSec;
                item.backingTranspose = recBackingTranspose;
                item.backingSpeed = recBackingSpeed;
            }

            processor.getLibrary().addTake(item);
            processor.getLibrary().saveDefault();
            sidebar->getStudioPanel().refreshTakesList();

            // Pin the recorded take's pitch trace onto the piano roll until user hits Clear Roll!
            activePinnedTake = item;
            auto pts = TakeRecorder::loadPitchTrace(TakeRecorder::getPitchFileForWav(juce::File(item.wavFilePath)));
            const double songOffset = item.backingFilePath.isNotEmpty() ? item.backingStartSeconds : 0.0;
            pitchGraph->setPinnedTake(item.name, pts, songOffset, item.durationSeconds);
        }
        recordingWithBacking = false;
        recBackingFilePath.clear();
    }
    else
    {
        stopTakePlayback();
        activePinnedTake = TakeItem{};
        pitchGraph->clearPinnedTake();
        pitchGraph->clearTrace();
        juce::String context = "Free Sing";
        recordingWithBacking = false;
        recBackingFilePath.clear();

        if (studioModeActive)
        {
            const auto s = processor.getBackingPlayer().getSnapshot();
            if (s.loaded)
            {
                context = s.title;
                if (withBackingTrack)
                {
                    if (s.loopEnabled && (s.positionSeconds < s.loopASeconds || s.positionSeconds >= s.loopBSeconds))
                        processor.getBackingPlayer().setPositionSeconds(s.loopASeconds);
                    const auto startSnap = processor.getBackingPlayer().getSnapshot();
                    recordingWithBacking = true;
                    recBackingFilePath = startSnap.filePath;
                    recBackingStartSec = startSnap.positionSeconds;
                    recBackingTranspose = startSnap.transposeSemitones;
                    recBackingSpeed = startSnap.speedRatio;
                }
            }
        }
        else
        {
            const auto sched = processor.getScheduler().getSnapshot(0.1, 0.1);
            if (sched.exerciseName.isNotEmpty())
                context = sched.exerciseName;
        }

        vocalMetrics.resetSession();
        // TakeRecorder records ONLY dry mono mic audio (never mixed with backing track)
        if (rec.startRecording(processor.getCurrentSampleRate(), context) && recordingWithBacking)
        {
            processor.getBackingPlayer().play();
        }
    }
}

void VocalTrainerEditor::playTake(const TakeItem& take, bool withBacking, double startOffsetSec)
{
    // Stop any current playback cleanly
    processor.getTakePlayer().pause();
    processor.getBackingPlayer().pause();
    activePinnedTake = take;

    const juce::File wav(take.wavFilePath);
    const auto curTake = processor.getTakePlayer().getSnapshot();
    if (!curTake.loaded || curTake.filePath != take.wavFilePath)
    {
        if (!processor.getTakePlayer().loadFile(wav, take.name))
            return;
    }

    const double actualDur = std::max(take.durationSeconds, processor.getTakePlayer().getSnapshot().durationSeconds);
    const double clampedOffset = std::clamp(startOffsetSec, 0.0, std::max(0.0, actualDur - 0.05));
    if (!pitchGraph->hasPinnedTake())
    {
        auto pts = TakeRecorder::loadPitchTrace(TakeRecorder::getPitchFileForWav(wav));
        const double songOffset = take.backingFilePath.isNotEmpty() ? take.backingStartSeconds : 0.0;
        pitchGraph->setPinnedTake(take.name, pts, songOffset, actualDur);
    }
    vocalMetrics.resetSession();

    playingTakeWithBacking = false;
    pauseBackingWhenTakeEnds = false;
    if (withBacking && take.backingFilePath.isNotEmpty())
    {
        const juce::File backingFile(take.backingFilePath);
        if (backingFile.existsAsFile())
        {
            const auto cur = processor.getBackingPlayer().getSnapshot();
            if (!cur.loaded || cur.filePath != take.backingFilePath)
                processor.getBackingPlayer().loadFile(backingFile);

            processor.getBackingPlayer().setTransposeSemitones(take.backingTranspose);
            processor.getBackingPlayer().setSpeedRatio(take.backingSpeed);
            processor.getBackingPlayer().setPositionSeconds(take.backingStartSeconds + clampedOffset * take.backingSpeed);
            processor.getBackingPlayer().play();
            playingTakeWithBacking = true;
            pauseBackingWhenTakeEnds = true;
        }
    }

    processor.getTakePlayer().setPositionSeconds(clampedOffset);
    processor.getTakePlayer().play();
    wasTakePlayingLastFrame = true;
}

void VocalTrainerEditor::stopTakePlayback()
{
    const bool wasTakePlaying = processor.getTakePlayer().getSnapshot().playing;
    processor.getTakePlayer().stop();
    if (wasTakePlaying || playingTakeWithBacking)
        processor.getBackingPlayer().pause();
    playingTakeWithBacking = false;
    pauseBackingWhenTakeEnds = false;
    wasTakePlayingLastFrame = false;
}

bool VocalTrainerEditor::isPinnedTakeLinkedToCurrentBacking() const
{
    if (!pitchGraph->hasPinnedTake() || activePinnedTake.wavFilePath.isEmpty() || activePinnedTake.backingFilePath.isEmpty())
        return false;
    const auto songSnap = processor.getBackingPlayer().getSnapshot();
    return songSnap.loaded && songSnap.filePath == activePinnedTake.backingFilePath;
}

double VocalTrainerEditor::getPinnedTakeDuration() const
{
    const auto takeSnap = processor.getTakePlayer().getSnapshot();
    if (takeSnap.loaded && takeSnap.filePath == activePinnedTake.wavFilePath)
        return std::max(activePinnedTake.durationSeconds, takeSnap.durationSeconds);
    return activePinnedTake.durationSeconds;
}

double VocalTrainerEditor::backingSecToTakeSec(double backingSec) const
{
    const double speed = (activePinnedTake.backingSpeed > 0.05) ? activePinnedTake.backingSpeed : 1.0;
    return (backingSec - activePinnedTake.backingStartSeconds) / speed;
}

void VocalTrainerEditor::seekBackingAndSyncTake(double backingSec)
{
    const auto songSnap = processor.getBackingPlayer().getSnapshot();
    if (!songSnap.loaded)
        return;

    const double clampedBacking = std::clamp(backingSec, 0.0, std::max(0.0, songSnap.durationSeconds));
    processor.getBackingPlayer().setPositionSeconds(clampedBacking);

    if (isPinnedTakeLinkedToCurrentBacking())
    {
        const double mappedTakeSec = backingSecToTakeSec(clampedBacking);
        const double takeDur = std::max(0.1, getPinnedTakeDuration());
        const bool wantSyncAudio = (songSnap.playing || processor.getTakePlayer().isPlaying())
                                   && sidebar->getStudioPanel().isWithBackingEnabled();

        const juce::File wav(activePinnedTake.wavFilePath);
        const auto curTake = processor.getTakePlayer().getSnapshot();
        if ((!curTake.loaded || curTake.filePath != activePinnedTake.wavFilePath) && wav.existsAsFile())
            processor.getTakePlayer().loadFile(wav, activePinnedTake.name);

        if (mappedTakeSec >= 0.0 && mappedTakeSec < std::max(0.05, takeDur - 0.02))
        {
            processor.getTakePlayer().setPositionSeconds(mappedTakeSec);
            pitchGraph->seekPinnedTakeView(mappedTakeSec, true);

            if (wantSyncAudio)
            {
                processor.getTakePlayer().play();
                playingTakeWithBacking = true;
                pauseBackingWhenTakeEnds = false;
                wasTakePlayingLastFrame = true;
            }
        }
        else
        {
            processor.getTakePlayer().pause();
            const double clampedEdge = std::clamp(mappedTakeSec, 0.0, std::max(0.0, takeDur - 0.05));
            processor.getTakePlayer().setPositionSeconds(clampedEdge);
            pitchGraph->seekPinnedTakeView(clampedEdge, true);
            playingTakeWithBacking = false;
            pauseBackingWhenTakeEnds = false;
            wasTakePlayingLastFrame = false;
        }
    }
    else if (!pitchGraph->hasPinnedTake())
    {
        pitchGraph->scrollLiveTraceToSongTime(clampedBacking);
    }
}

void VocalTrainerEditor::toggleStudioPlayPause()
{
    const auto songSnap = processor.getBackingPlayer().getSnapshot();
    const bool takeActive = processor.getTakePlayer().isPlaying();

    if (songSnap.playing || takeActive)
    {
        processor.getBackingPlayer().pause();
        processor.getTakePlayer().pause();
        playingTakeWithBacking = false;
        pauseBackingWhenTakeEnds = false;
        wasTakePlayingLastFrame = false;
        return;
    }

    if (songSnap.loaded)
    {
        if (isPinnedTakeLinkedToCurrentBacking() && sidebar->getStudioPanel().isWithBackingEnabled())
        {
            const double mappedTakeSec = backingSecToTakeSec(songSnap.positionSeconds);
            const double takeDur = std::max(0.1, getPinnedTakeDuration());
            if (mappedTakeSec >= 0.0 && mappedTakeSec < std::max(0.05, takeDur - 0.05))
            {
                const juce::File wav(activePinnedTake.wavFilePath);
                const auto curTake = processor.getTakePlayer().getSnapshot();
                if ((!curTake.loaded || curTake.filePath != activePinnedTake.wavFilePath) && wav.existsAsFile())
                    processor.getTakePlayer().loadFile(wav, activePinnedTake.name);

                processor.getTakePlayer().setPositionSeconds(mappedTakeSec);
                processor.getTakePlayer().play();
                processor.getBackingPlayer().play();
                playingTakeWithBacking = true;
                pauseBackingWhenTakeEnds = false;
                wasTakePlayingLastFrame = true;
                return;
            }
        }
        processor.getBackingPlayer().play();
    }
    else if (pitchGraph->hasPinnedTake() && activePinnedTake.wavFilePath.isNotEmpty())
    {
        playTake(activePinnedTake, false, pitchGraph->getPinnedTakeCursorSec());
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
    songTransportBar->refreshLanguage();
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
    const double wallSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dtSec = std::clamp(wallSec - lastTimerWallSec, 0.0, 0.1);
    lastTimerWallSec = wallSec;

    const bool isRec = processor.getTakeRecorder().isRecording();
    const double recSec = processor.getTakeRecorder().getRecordingDurationSeconds();
    const float peakAmp = processor.getInputPeakLevel();

    // Auto-pause synced backing track when take playback naturally reaches its end
    if (wasTakePlayingLastFrame && !takeSnap.playing && playingTakeWithBacking)
    {
        if (pauseBackingWhenTakeEnds)
            processor.getBackingPlayer().pause();
        playingTakeWithBacking = false;
        pauseBackingWhenTakeEnds = false;
    }

    // Reaper-style clip sync: while backing track plays across a pinned take's window, play/resync the take automatically!
    const bool linkedTake = isPinnedTakeLinkedToCurrentBacking();
    if (processor.getBackingPlayer().isPlaying() && !isRec && linkedTake && sidebar->getStudioPanel().isWithBackingEnabled())
    {
        const double mappedTakeSec = backingSecToTakeSec(songSnap.positionSeconds);
        const double takeDur = std::max(0.1, getPinnedTakeDuration());
        if (mappedTakeSec >= 0.0 && mappedTakeSec < std::max(0.05, takeDur - 0.08))
        {
            if (!takeSnap.playing)
            {
                const juce::File wav(activePinnedTake.wavFilePath);
                if ((!takeSnap.loaded || takeSnap.filePath != activePinnedTake.wavFilePath) && wav.existsAsFile())
                    processor.getTakePlayer().loadFile(wav, activePinnedTake.name);
                processor.getTakePlayer().setPositionSeconds(mappedTakeSec);
                processor.getTakePlayer().play();
                playingTakeWithBacking = true;
                pauseBackingWhenTakeEnds = false;
            }
            else if (std::abs(takeSnap.positionSeconds - mappedTakeSec) > 0.28)
            {
                // Keep take locked if backing track looped (A-B loop) or jumped
                processor.getTakePlayer().setPositionSeconds(mappedTakeSec);
                pitchGraph->seekPinnedTakeView(mappedTakeSec, false);
            }
        }
        else if (takeSnap.playing)
        {
            processor.getTakePlayer().pause();
            playingTakeWithBacking = false;
        }
    }
    wasTakePlayingLastFrame = processor.getTakePlayer().isPlaying();

    // Smart non-drifting timeline clock: only advances while running an exercise, recording, or actively singing
    if (pitch.voiced && !takeSnap.playing)
        voiceActivityTailSec = 0.35;
    else
        voiceActivityTailSec = std::max(0.0, voiceActivityTailSec - dtSec);

    const bool timelineAdvancing = sched.playing || isRec || (voiceActivityTailSec > 0.0);
    if (timelineAdvancing && !pitchGraph->hasPinnedTake())
        graphTimeSec += dtSec;

    // Update vocal metrics & record synced pitch + waveform amplitude sample when recording
    const bool hasTarget = sched.hasActiveTarget && !studioModeActive && !takeSnap.playing;
    vocalMetrics.pushMeasurement(wallSec - startTimeSeconds, pitch, hasTarget, sched.activeTargetMidi);
    if (isRec)
    {
        const double centsErr = hasTarget ? (pitch.midiNote - sched.activeTargetMidi) * 100.0 : pitch.centsOff;
        processor.getTakeRecorder().appendPitchSample(pitch.midiNote, centsErr, pitch.voiced, peakAmp);
    }

    topBar->updateReadout(pitch,
                          peakAmp,
                          processor.getLibrary().getProfile().noiseGateDb,
                          sched,
                          studioModeActive && songSnap.loaded,
                          takeSnap.playing);
    controlDeck->updateTransportState(sched, isRec, recSec);
    sidebar->updateActiveState(sched, songSnap, takeSnap);

    if (studioModeActive && !editorOverlayOpen)
    {
        const double speed = (activePinnedTake.backingSpeed > 0.05) ? activePinnedTake.backingSpeed : 1.0;
        const double takeStart = linkedTake ? activePinnedTake.backingStartSeconds : 0.0;
        const double takeEnd = linkedTake ? (activePinnedTake.backingStartSeconds + getPinnedTakeDuration() * speed) : 0.0;
        songTransportBar->updateState(songSnap,
                                      sidebar->getStudioPanel().getActiveSongSourceUrl(),
                                      isRec,
                                      recSec,
                                      linkedTake,
                                      takeStart,
                                      takeEnd);
    }

    if (!editorOverlayOpen)
    {
        pitchGraph->setMetrics(vocalMetrics.getSnapshot());
        pitchGraph->setSongModeStatus(studioModeActive && songSnap.loaded, songSnap);
        pitchGraph->updateTakePlaybackPosition(takeSnap.playing, takeSnap.positionSeconds);
        pitchGraph->pushFrame(graphTimeSec, pitch, sched, peakAmp, isRec, timelineAdvancing);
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
        if (studioModeActive)
        {
            toggleStudioPlayPause();
        }
        else
        {
            processor.getScheduler().togglePlayPause();
        }
        return true;
    }

    if (studioModeActive)
    {
        if (key == juce::KeyPress::leftKey)
        {
            const auto s = processor.getBackingPlayer().getSnapshot();
            seekBackingAndSyncTake(s.positionSeconds + (key.getModifiers().isShiftDown() ? -10.0 : -5.0));
            return true;
        }
        if (key == juce::KeyPress::rightKey)
        {
            const auto s = processor.getBackingPlayer().getSnapshot();
            seekBackingAndSyncTake(s.positionSeconds + (key.getModifiers().isShiftDown() ? +10.0 : +5.0));
            return true;
        }
        if (key == juce::KeyPress::homeKey)
        {
            seekBackingAndSyncTake(0.0);
            return true;
        }
        if (key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M')
        {
            processor.getBackingPlayer().toggleMuted();
            return true;
        }
        return false;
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

// ----- Global Drag & Drop (drop backing track or YouTube URL anywhere) -----

bool VocalTrainerEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    return sidebar->getStudioPanel().isInterestedInFileDrag(files);
}

void VocalTrainerEditor::filesDropped(const juce::StringArray& files, int x, int y)
{
    if (editorOverlayOpen)
        toggleCustomEditor();
    sidebar->selectStudioTab();
    sidebar->getStudioPanel().filesDropped(files, x, y);
}

bool VocalTrainerEditor::isInterestedInTextDrag(const juce::String& text)
{
    return YouTubeAudioImporter::isValidYouTubeUrl(text);
}

void VocalTrainerEditor::textDropped(const juce::String& text, int x, int y)
{
    if (editorOverlayOpen)
        toggleCustomEditor();
    sidebar->selectStudioTab();
    sidebar->getStudioPanel().textDropped(text, x, y);
}

void VocalTrainerEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgDeep);
}

void VocalTrainerEditor::resized()
{
    auto area = getLocalBounds();
    topBar->setBounds(area.removeFromTop(64));
    controlDeck->setBounds(area.removeFromBottom(controlDeck->getPreferredHeight()));

    if (editorOverlayOpen)
    {
        songTransportBar->setVisible(false);
        exerciseEditor->setBounds(area);
    }
    else
    {
        sidebar->setBounds(area.removeFromLeft(292));
        const bool showSongBar = studioModeActive;
        songTransportBar->setVisible(showSongBar);
        if (showSongBar)
            songTransportBar->setBounds(area.removeFromBottom(70));
        pitchGraph->setBounds(area);
    }
}

} // namespace vt
