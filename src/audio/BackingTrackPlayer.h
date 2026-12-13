#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <signalsmith-stretch.h>
#include <atomic>
#include <vector>

namespace vt
{

struct BackingTrackSnapshot
{
    bool loaded = false;
    bool playing = false;
    juce::String title;
    juce::String filePath;
    double positionSeconds = 0.0;
    double durationSeconds = 0.0;
    bool loopEnabled = false;
    double loopASeconds = 0.0;
    double loopBSeconds = 0.0;
    float volume = 0.75f;
    bool muted = false;
    float transposeSemitones = 0.0f;
    double speedRatio = 1.0;
};

// Audio-thread-safe backing track player supporting WAV/MP3/FLAC/OGG/AIFF,
// instant seeking, A/B phrase looping, and independent pitch-shift / time-stretch
// via Signalsmith Stretch.
class BackingTrackPlayer
{
public:
    BackingTrackPlayer();

    void prepare(double sampleRate, int maxBlockSize);
    void releaseResources();

    // Message-thread load/unload (decodes and resamples to engine sampleRate)
    bool loadFile(const juce::File& file, const juce::String& displayTitle = {}, juce::String* errorOut = nullptr);
    void unload();

    void play();
    void pause();
    void togglePlayPause();
    void stop();

    void setPositionSeconds(double sec);
    void skipBySeconds(double deltaSec);
    void restart();
    void setLoopA(double sec);
    void setLoopB(double sec);
    void setLoopRange(double aSec, double bSec);
    void setLoopEnabled(bool enabled);
    void clearLoop();

    void setVolume(float vol) noexcept;
    void setMuted(bool shouldMute) noexcept;
    void toggleMuted() noexcept;
    void setTransposeSemitones(float semitones);
    void setSpeedRatio(double ratio);

    // Renders backing track audio and mixes into outL/outR on the audio thread
    void renderAndAdd(float* outL, float* outR, int numSamples) noexcept;
    bool isPlaying() const noexcept { return playingAtomic.load(std::memory_order_relaxed); }

    BackingTrackSnapshot getSnapshot() const;

    static juce::String getSupportedWildcard();

private:
    juce::AudioFormatManager formatManager;
    mutable juce::SpinLock lock;

    juce::AudioBuffer<float> songBuffer;
    double engineSampleRate = 48000.0;
    double durationSeconds = 0.0;
    juce::String currentTitle;
    juce::String currentFilePath;

    bool loaded = false;
    bool playing = false;
    std::atomic<bool> playingAtomic { false };
    double readPosSamples = 0.0;

    bool loopEnabled = false;
    double loopASec = 0.0;
    double loopBSec = 0.0;

    std::atomic<float> volume { 0.75f };
    std::atomic<bool> muted { false };
    float transposeSemitones = 0.0f;
    double speedRatio = 1.0;

    signalsmith::stretch::SignalsmithStretch<float> stretcher;
    std::vector<float> scratchInL;
    std::vector<float> scratchInR;
    std::vector<float> scratchOutL;
    std::vector<float> scratchOutR;

    void readFromSongWrappedLocked(float* dstL, float* dstR, int count) noexcept;
};

} // namespace vt
