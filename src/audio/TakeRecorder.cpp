#include "TakeRecorder.h"
#include <algorithm>

namespace vt
{

TakeRecorder::TakeRecorder()
{
    writerThread.startThread();
}

TakeRecorder::~TakeRecorder()
{
    if (isRecording())
        stopRecording(0.0, 0.0);
    writerThread.stopThread(3000);
}

juce::File TakeRecorder::getTakesDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("VocalTrainer")
        .getChildFile("takes");
}

juce::File TakeRecorder::getPitchFileForWav(const juce::File& wavFile)
{
    return wavFile.withFileExtension(".pitch.json");
}

bool TakeRecorder::startRecording(double sampleRate,
                                  const juce::String& contextLabel,
                                  const juce::File& explicitTargetWav)
{
    if (isRecording())
        stopRecording(0.0, 0.0);

    recordSampleRate = std::max(8000.0, sampleRate);
    currentContextLabel = contextLabel;

    juce::File target = explicitTargetWav;
    if (target == juce::File())
    {
        auto dir = getTakesDirectory();
        if (!dir.exists())
            dir.createDirectory();
        const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S");
        currentTakeId = "take_" + stamp;
        target = dir.getChildFile(currentTakeId + ".wav");
    }
    else
    {
        auto parent = target.getParentDirectory();
        if (!parent.exists())
            parent.createDirectory();
        currentTakeId = target.getFileNameWithoutExtension();
    }

    target.deleteFile();
    auto fileStream = std::unique_ptr<juce::FileOutputStream>(target.createOutputStream());
    if (fileStream == nullptr)
        return false;

    juce::WavAudioFormat wavFormat;
    auto* rawWriter = wavFormat.createWriterFor(fileStream.get(), recordSampleRate, 1, 24, {}, 0);
    if (rawWriter == nullptr)
        return false;

    fileStream.release(); // Owned by rawWriter

    {
        const juce::SpinLock::ScopedLockType sl(writerLock);
        threadedWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(rawWriter, writerThread, 65536);
    }

    currentWavFile = target;
    recordedSamples.store(0, std::memory_order_relaxed);
    recordedPitch.clear();
    recordedPitch.reserve(4096);
    recording.store(true, std::memory_order_release);
    return true;
}

void TakeRecorder::writeMonoSamples(const float* monoSamples, int numSamples) noexcept
{
    if (!recording.load(std::memory_order_acquire) || monoSamples == nullptr || numSamples <= 0)
        return;

    const juce::SpinLock::ScopedTryLockType sl(writerLock);
    if (sl.isLocked() && threadedWriter != nullptr)
    {
        const float* channels[1] = { monoSamples };
        threadedWriter->write(channels, numSamples);
        recordedSamples.fetch_add(numSamples, std::memory_order_relaxed);
    }
}

void TakeRecorder::appendPitchSample(double midiNote, double centsError, bool voiced, float peakAmp)
{
    if (!recording.load(std::memory_order_acquire))
        return;

    RecordedPitchPoint pt;
    pt.timeSec = getRecordingDurationSeconds();
    pt.midiNote = midiNote;
    pt.centsError = centsError;
    pt.peakAmp = std::clamp(peakAmp, 0.0f, 1.0f);
    pt.voiced = voiced;
    recordedPitch.push_back(pt);
}

double TakeRecorder::getRecordingDurationSeconds() const noexcept
{
    const auto samples = recordedSamples.load(std::memory_order_relaxed);
    return (recordSampleRate > 0.0) ? (static_cast<double>(samples) / recordSampleRate) : 0.0;
}

TakeMetadata TakeRecorder::stopRecording(double inTunePercent, double avgBiasCents)
{
    TakeMetadata meta;
    if (!recording.exchange(false, std::memory_order_acq_rel))
        return meta;

    {
        const juce::SpinLock::ScopedLockType sl(writerLock);
        threadedWriter.reset(); // Flushes & closes WAV file
    }

    meta.id = currentTakeId;
    meta.contextLabel = currentContextLabel;
    meta.name = (currentContextLabel.isNotEmpty() ? currentContextLabel : "Take")
                + " (" + juce::Time::getCurrentTime().formatted("%H:%M:%S") + ")";
    meta.wavFilePath = currentWavFile.getFullPathName();
    meta.durationSeconds = getRecordingDurationSeconds();
    meta.inTunePercent = inTunePercent;
    meta.avgBiasCents = avgBiasCents;
    meta.createdIso = juce::Time::getCurrentTime().toISO8601(true);

    savePitchTrace(getPitchFileForWav(currentWavFile), recordedPitch);
    return meta;
}

bool TakeRecorder::savePitchTrace(const juce::File& pitchFile, const std::vector<RecordedPitchPoint>& points)
{
    juce::Array<juce::var> arr;
    arr.ensureStorageAllocated(static_cast<int>(points.size()));
    for (const auto& p : points)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("t", p.timeSec);
        o->setProperty("m", p.midiNote);
        o->setProperty("c", p.centsError);
        o->setProperty("a", p.peakAmp);
        o->setProperty("v", p.voiced);
        arr.add(juce::var(o));
    }

    auto* root = new juce::DynamicObject();
    root->setProperty("points", arr);
    return pitchFile.replaceWithText(juce::JSON::toString(juce::var(root), false));
}

std::vector<RecordedPitchPoint> TakeRecorder::loadPitchTrace(const juce::File& pitchFile)
{
    std::vector<RecordedPitchPoint> out;
    if (!pitchFile.existsAsFile())
        return out;

    const auto parsed = juce::JSON::parse(pitchFile.loadFileAsString());
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return out;

    if (auto* arr = root->getProperty("points").getArray())
    {
        out.reserve(static_cast<size_t>(arr->size()));
        for (const auto& item : *arr)
        {
            if (auto* o = item.getDynamicObject())
            {
                RecordedPitchPoint pt;
                pt.timeSec = static_cast<double>(o->getProperty("t"));
                pt.midiNote = static_cast<double>(o->getProperty("m"));
                pt.centsError = static_cast<double>(o->getProperty("c"));
                pt.peakAmp = o->hasProperty("a") ? static_cast<float>(o->getProperty("a")) : 0.0f;
                pt.voiced = static_cast<bool>(o->getProperty("v"));
                out.push_back(pt);
            }
        }
    }
    return out;
}

} // namespace vt
