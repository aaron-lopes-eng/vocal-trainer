#include "BackingTrackPlayer.h"
#include <algorithm>
#include <cmath>

namespace vt
{

BackingTrackPlayer::BackingTrackPlayer()
{
    formatManager.registerBasicFormats();
    prepare(48000.0, 1024);
}

juce::String BackingTrackPlayer::getSupportedWildcard()
{
    return "*.wav;*.mp3;*.flac;*.ogg;*.aiff;*.aif";
}

void BackingTrackPlayer::prepare(double sampleRate, int maxBlockSize)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    engineSampleRate = std::max(8000.0, sampleRate);
    stretcher.presetDefault(2, static_cast<float>(engineSampleRate));
    stretcher.setTransposeSemitones(transposeSemitones);

    const size_t maxBuf = static_cast<size_t>(std::max(2048, maxBlockSize * 4));
    scratchInL.assign(maxBuf, 0.0f);
    scratchInR.assign(maxBuf, 0.0f);
    scratchOutL.assign(maxBuf, 0.0f);
    scratchOutR.assign(maxBuf, 0.0f);
}

void BackingTrackPlayer::releaseResources()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
    playingAtomic.store(false, std::memory_order_relaxed);
    stretcher.reset();
}

bool BackingTrackPlayer::loadFile(const juce::File& file, const juce::String& displayTitle, juce::String* errorOut)
{
    if (!file.existsAsFile())
    {
        if (errorOut) *errorOut = "Audio file not found.";
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr)
    {
        if (errorOut) *errorOut = "Unsupported audio format: " + file.getFileExtension();
        return false;
    }

    const double srcRate = std::max(8000.0, reader->sampleRate);
    // Cap at 20 minutes to prevent excessive RAM usage
    const int64_t maxSrcSamples = static_cast<int64_t>(srcRate * 20.0 * 60.0);
    const int64_t srcLength = std::min<int64_t>(reader->lengthInSamples, maxSrcSamples);
    if (srcLength <= 0)
    {
        if (errorOut) *errorOut = "Audio file is empty.";
        return false;
    }

    juce::AudioBuffer<float> rawBuf(static_cast<int>(std::max<unsigned int>(1u, reader->numChannels)),
                                    static_cast<int>(srcLength));
    if (!reader->read(&rawBuf, 0, static_cast<int>(srcLength), 0, true, true))
    {
        if (errorOut) *errorOut = "Failed to decode audio file.";
        return false;
    }

    double targetRate = 48000.0;
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        targetRate = engineSampleRate;
    }

    // Build stereo buffer at engine sample rate
    juce::AudioBuffer<float> decodedStereo;
    if (std::abs(srcRate - targetRate) < 1.0)
    {
        decodedStereo.setSize(2, rawBuf.getNumSamples());
        decodedStereo.copyFrom(0, 0, rawBuf, 0, 0, rawBuf.getNumSamples());
        decodedStereo.copyFrom(1, 0, rawBuf, rawBuf.getNumChannels() > 1 ? 1 : 0, 0, rawBuf.getNumSamples());
    }
    else
    {
        const double ratio = srcRate / targetRate;
        const int outSamples = std::max(1, static_cast<int>(std::ceil(static_cast<double>(rawBuf.getNumSamples()) / ratio)));
        decodedStereo.setSize(2, outSamples);

        for (int ch = 0; ch < 2; ++ch)
        {
            const int srcCh = (ch < rawBuf.getNumChannels()) ? ch : 0;
            juce::LagrangeInterpolator resampler;
            resampler.reset();
            resampler.process(ratio, rawBuf.getReadPointer(srcCh), decodedStereo.getWritePointer(ch), outSamples);
        }
    }

    const juce::SpinLock::ScopedLockType sl(lock);
    songBuffer = std::move(decodedStereo);
    durationSeconds = static_cast<double>(songBuffer.getNumSamples()) / engineSampleRate;
    currentTitle = displayTitle.isNotEmpty() ? displayTitle : file.getFileNameWithoutExtension();
    currentFilePath = file.getFullPathName();
    loaded = true;
    playing = false;
    playingAtomic.store(false, std::memory_order_relaxed);
    readPosSamples = 0.0;
    loopEnabled = false;
    loopASec = 0.0;
    loopBSec = durationSeconds;
    stretcher.reset();
    return true;
}

void BackingTrackPlayer::unload()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
    playingAtomic.store(false, std::memory_order_relaxed);
    loaded = false;
    songBuffer.setSize(0, 0);
    durationSeconds = 0.0;
    currentTitle.clear();
    currentFilePath.clear();
    readPosSamples = 0.0;
    loopEnabled = false;
    loopASec = 0.0;
    loopBSec = 0.0;
    stretcher.reset();
}

void BackingTrackPlayer::play()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    if (readPosSamples >= static_cast<double>(songBuffer.getNumSamples()) - 1.0)
        readPosSamples = loopEnabled ? (loopASec * engineSampleRate) : 0.0;
    playing = true;
    playingAtomic.store(true, std::memory_order_relaxed);
}

void BackingTrackPlayer::pause()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
    playingAtomic.store(false, std::memory_order_relaxed);
}

void BackingTrackPlayer::togglePlayPause()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    if (playing)
    {
        playing = false;
        playingAtomic.store(false, std::memory_order_relaxed);
    }
    else
    {
        if (readPosSamples >= static_cast<double>(songBuffer.getNumSamples()) - 1.0)
            readPosSamples = loopEnabled ? (loopASec * engineSampleRate) : 0.0;
        playing = true;
        playingAtomic.store(true, std::memory_order_relaxed);
    }
}

void BackingTrackPlayer::stop()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    playing = false;
    playingAtomic.store(false, std::memory_order_relaxed);
    readPosSamples = loopEnabled ? (loopASec * engineSampleRate) : 0.0;
    stretcher.reset();
}

void BackingTrackPlayer::setPositionSeconds(double sec)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    const double clamped = std::clamp(sec, 0.0, durationSeconds);
    readPosSamples = clamped * engineSampleRate;
    stretcher.reset();
}

void BackingTrackPlayer::skipBySeconds(double deltaSec)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded || engineSampleRate <= 0.0) return;
    const double curSec = readPosSamples / engineSampleRate;
    const double lo = loopEnabled ? loopASec : 0.0;
    const double hi = loopEnabled ? loopBSec : durationSeconds;
    const double nextSec = std::clamp(curSec + deltaSec, lo, std::max(lo, hi));
    readPosSamples = nextSec * engineSampleRate;
    stretcher.reset();
}

void BackingTrackPlayer::restart()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    readPosSamples = loopEnabled ? (loopASec * engineSampleRate) : 0.0;
    stretcher.reset();
}

void BackingTrackPlayer::setLoopA(double sec)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    loopASec = std::clamp(sec, 0.0, std::max(0.0, durationSeconds - 0.25));
    if (loopBSec <= loopASec + 0.25)
        loopBSec = durationSeconds;
}

void BackingTrackPlayer::setLoopB(double sec)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    loopBSec = std::clamp(sec, loopASec + 0.25, durationSeconds);
}

void BackingTrackPlayer::setLoopRange(double aSec, double bSec)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    if (!loaded) return;
    const double lo = std::clamp(std::min(aSec, bSec), 0.0, durationSeconds);
    const double hi = std::clamp(std::max(aSec, bSec), lo + 0.25, durationSeconds);
    loopASec = lo;
    loopBSec = hi;
}

void BackingTrackPlayer::setLoopEnabled(bool enabled)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    loopEnabled = enabled && loaded && (loopBSec > loopASec + 0.2);
}

void BackingTrackPlayer::clearLoop()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    loopEnabled = false;
    loopASec = 0.0;
    loopBSec = durationSeconds;
}

void BackingTrackPlayer::setVolume(float vol) noexcept
{
    volume.store(std::clamp(vol, 0.0f, 1.5f), std::memory_order_relaxed);
}

void BackingTrackPlayer::setMuted(bool shouldMute) noexcept
{
    muted.store(shouldMute, std::memory_order_relaxed);
}

void BackingTrackPlayer::toggleMuted() noexcept
{
    muted.store(!muted.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

void BackingTrackPlayer::setTransposeSemitones(float semitones)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    transposeSemitones = std::clamp(semitones, -12.0f, 12.0f);
    stretcher.setTransposeSemitones(transposeSemitones);
}

void BackingTrackPlayer::setSpeedRatio(double ratio)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    speedRatio = std::clamp(ratio, 0.65, 1.35);
}

void BackingTrackPlayer::readFromSongWrappedLocked(float* dstL, float* dstR, int count) noexcept
{
    const int totalSamples = songBuffer.getNumSamples();
    if (totalSamples <= 0 || count <= 0)
        return;

    const float* srcL = songBuffer.getReadPointer(0);
    const float* srcR = songBuffer.getReadPointer(1);

    const double loopStartSample = loopEnabled ? std::clamp(loopASec * engineSampleRate, 0.0, static_cast<double>(totalSamples - 1)) : 0.0;
    const double loopEndSample = loopEnabled ? std::clamp(loopBSec * engineSampleRate, loopStartSample + 100.0, static_cast<double>(totalSamples))
                                             : static_cast<double>(totalSamples);

    for (int i = 0; i < count; ++i)
    {
        if (loopEnabled && readPosSamples >= loopEndSample)
            readPosSamples = loopStartSample;

        if (readPosSamples >= static_cast<double>(totalSamples))
        {
            dstL[i] = 0.0f;
            dstR[i] = 0.0f;
            playing = false;
            playingAtomic.store(false, std::memory_order_relaxed);
            continue;
        }

        const int idx = static_cast<int>(readPosSamples);
        dstL[i] = srcL[idx];
        dstR[i] = srcR[idx];
        readPosSamples += 1.0;
    }
}

void BackingTrackPlayer::renderAndAdd(float* outL, float* outR, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    const juce::SpinLock::ScopedTryLockType sl(lock);
    if (!sl.isLocked() || !loaded || !playing || songBuffer.getNumSamples() <= 0)
        return;

    const float gain = muted.load(std::memory_order_relaxed) ? 0.0f : volume.load(std::memory_order_relaxed);
    const bool bypassStretch = (std::abs(transposeSemitones) < 0.01f && std::abs(speedRatio - 1.0) < 0.005);

    if (bypassStretch)
    {
        const int chunk = std::min(numSamples, static_cast<int>(scratchOutL.size()));
        int done = 0;
        while (done < numSamples && playing)
        {
            const int n = std::min(chunk, numSamples - done);
            readFromSongWrappedLocked(scratchOutL.data(), scratchOutR.data(), n);
            if (gain > 0.0001f)
            {
                for (int i = 0; i < n; ++i)
                {
                    if (outL != nullptr) outL[done + i] += scratchOutL[static_cast<size_t>(i)] * gain;
                    if (outR != nullptr) outR[done + i] += scratchOutR[static_cast<size_t>(i)] * gain;
                }
            }
            done += n;
        }
        return;
    }

    // Time-stretch / pitch-shift path via Signalsmith Stretch
    const int maxOutChunk = std::min(numSamples, static_cast<int>(scratchOutL.size()));
    int done = 0;
    while (done < numSamples && playing)
    {
        const int outN = std::min(maxOutChunk, numSamples - done);
        const int inN = std::clamp(static_cast<int>(std::round(static_cast<double>(outN) * speedRatio)),
                                   1, static_cast<int>(scratchInL.size()));

        readFromSongWrappedLocked(scratchInL.data(), scratchInR.data(), inN);

        float* inPtrs[2] = { scratchInL.data(), scratchInR.data() };
        float* outPtrs[2] = { scratchOutL.data(), scratchOutR.data() };
        stretcher.process(inPtrs, inN, outPtrs, outN);

        if (gain > 0.0001f)
        {
            for (int i = 0; i < outN; ++i)
            {
                const float l = std::clamp(scratchOutL[static_cast<size_t>(i)] * gain, -1.5f, 1.5f);
                const float r = std::clamp(scratchOutR[static_cast<size_t>(i)] * gain, -1.5f, 1.5f);
                if (outL != nullptr) outL[done + i] += l;
                if (outR != nullptr) outR[done + i] += r;
            }
        }
        done += outN;
    }
}

BackingTrackSnapshot BackingTrackPlayer::getSnapshot() const
{
    const juce::SpinLock::ScopedLockType sl(lock);
    BackingTrackSnapshot s;
    s.loaded = loaded;
    s.playing = playing;
    s.title = currentTitle;
    s.filePath = currentFilePath;
    s.durationSeconds = durationSeconds;
    s.positionSeconds = (engineSampleRate > 0.0) ? (readPosSamples / engineSampleRate) : 0.0;
    s.loopEnabled = loopEnabled;
    s.loopASeconds = loopASec;
    s.loopBSeconds = loopBSec;
    s.volume = volume.load(std::memory_order_relaxed);
    s.muted = muted.load(std::memory_order_relaxed);
    s.transposeSemitones = transposeSemitones;
    s.speedRatio = speedRatio;
    return s;
}

} // namespace vt
