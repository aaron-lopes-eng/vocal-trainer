#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <vector>

namespace vt
{

struct RecordedPitchPoint
{
    double timeSec = 0.0;
    double midiNote = 0.0;
    double centsError = 0.0;
    float peakAmp = 0.0f;
    bool voiced = false;
};

struct TakeMetadata
{
    juce::String id;
    juce::String name;
    juce::String contextLabel;   // e.g. exercise or song name
    juce::String wavFilePath;
    double durationSeconds = 0.0;
    double inTunePercent = 0.0;
    double avgBiasCents = 0.0;
    juce::String createdIso;
};

// Audio-thread-safe dry vocal WAV recorder with synchronized pitch-trace JSON persistence.
class TakeRecorder
{
public:
    TakeRecorder();
    ~TakeRecorder();

    static juce::File getTakesDirectory();
    static juce::File getPitchFileForWav(const juce::File& wavFile);

    bool startRecording(double sampleRate,
                        const juce::String& contextLabel,
                        const juce::File& explicitTargetWav = {});

    // Audio-thread write (lock-free via ThreadedWriter)
    void writeMonoSamples(const float* monoSamples, int numSamples) noexcept;

    // UI-thread pitch + waveform amplitude sample logging while recording
    void appendPitchSample(double midiNote, double centsError, bool voiced, float peakAmp = 0.0f);

    // Stops recording, flushes WAV + pitch JSON, and returns metadata
    TakeMetadata stopRecording(double inTunePercent, double avgBiasCents);

    bool isRecording() const noexcept { return recording.load(std::memory_order_acquire); }
    double getRecordingDurationSeconds() const noexcept;

    static bool savePitchTrace(const juce::File& pitchFile, const std::vector<RecordedPitchPoint>& points);
    static std::vector<RecordedPitchPoint> loadPitchTrace(const juce::File& pitchFile);

private:
    juce::TimeSliceThread writerThread { "VocalTakeWriterThread" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;
    juce::SpinLock writerLock;

    std::atomic<bool> recording { false };
    std::atomic<int64_t> recordedSamples { 0 };
    double recordSampleRate = 48000.0;

    juce::File currentWavFile;
    juce::String currentTakeId;
    juce::String currentContextLabel;
    std::vector<RecordedPitchPoint> recordedPitch;
};

} // namespace vt
