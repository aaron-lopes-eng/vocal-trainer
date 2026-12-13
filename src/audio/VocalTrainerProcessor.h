#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../model/PresetLibrary.h"
#include "ExerciseScheduler.h"
#include "PianoGuideSynth.h"
#include "BackingTrackPlayer.h"
#include "TakeRecorder.h"
#include <atomic>
#include <array>
#include <vector>

namespace vt
{

class VocalTrainerProcessor final : public juce::AudioProcessor
{
public:
    VocalTrainerProcessor();
    ~VocalTrainerProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vocal Trainer"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Library & profile access (message thread)
    PresetLibrary& getLibrary() noexcept { return library; }
    const PresetLibrary& getLibrary() const noexcept { return library; }
    void applyProfileSettings();

    // Scheduler, backing track, and take recording/playback access
    ExerciseScheduler& getScheduler() noexcept { return scheduler; }
    const ExerciseScheduler& getScheduler() const noexcept { return scheduler; }

    BackingTrackPlayer& getBackingPlayer() noexcept { return backingPlayer; }
    const BackingTrackPlayer& getBackingPlayer() const noexcept { return backingPlayer; }

    BackingTrackPlayer& getTakePlayer() noexcept { return takePlayer; }
    const BackingTrackPlayer& getTakePlayer() const noexcept { return takePlayer; }

    TakeRecorder& getTakeRecorder() noexcept { return takeRecorder; }
    const TakeRecorder& getTakeRecorder() const noexcept { return takeRecorder; }

    void stopPlayback();
    void repeatCurrentKey();
    void stepKeyDelta(int delta);
    void stepExerciseDelta(int delta);

    // Interactive piano key preview (UI thread -> lock-free audio thread)
    void triggerPreviewNote(int midiNote, bool isNoteOn, float velocity = 0.72f);

    // Drain latest dry mono samples for pitch analysis on UI/analysis side
    int readAnalysisSamples(float* dest, int maxSamples);

    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(std::memory_order_relaxed); }
    float getInputPeakLevel() const noexcept { return inputPeakLevel.load(std::memory_order_relaxed); }

private:
    struct PreviewEvent
    {
        int midiNote = 60;
        float velocity = 0.72f;
        bool isNoteOn = true;
        bool isAllNotesOff = false;
    };

    PresetLibrary library;
    ExerciseScheduler scheduler;
    PianoGuideSynth synth;
    BackingTrackPlayer backingPlayer;
    BackingTrackPlayer takePlayer;
    TakeRecorder takeRecorder;
    std::vector<float> dryBlockScratch;
    std::vector<float> takeScratchL;
    std::vector<float> takeScratchR;

    // Lock-free FIFO for dry mono audio -> PitchDetector
    static constexpr int kAnalysisFifoSize = 16384;
    juce::AbstractFifo analysisFifo { kAnalysisFifoSize };
    std::vector<float> analysisBuffer;

    // Lock-free FIFO for piano preview / all-notes-off commands
    static constexpr int kPreviewFifoSize = 64;
    juce::AbstractFifo previewFifo { kPreviewFifoSize };
    std::array<PreviewEvent, kPreviewFifoSize> previewEvents {};

    std::atomic<double> currentSampleRate { 48000.0 };
    std::atomic<float> inputGainLinear { 1.0f };
    std::atomic<float> guideVolume { 0.65f };
    std::atomic<bool> monitorDry { false };
    std::atomic<int> inputChannelMode { static_cast<int>(InputChannelMode::StereoSum) };
    std::atomic<float> inputPeakLevel { 0.0f };

    void pushAllNotesOff();
    void processPreviewEvents();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalTrainerProcessor)
};

} // namespace vt
