#include "VocalTrainerProcessor.h"
#include "../ui/VocalTrainerEditor.h"
#include <algorithm>
#include <cmath>

namespace vt
{

VocalTrainerProcessor::VocalTrainerProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    analysisBuffer.resize(static_cast<size_t>(kAnalysisFifoSize), 0.0f);

    library.loadDefault();
    applyProfileSettings();

    // Load default routine (10 Min Daily Warm-Up) on startup
    const auto& prof = library.getProfile();
    if (const auto* r = library.findRoutine(prof.lastSelectedRoutineId))
    {
        scheduler.loadRoutine(*r, library.getExercises());
    }
    else if (!library.getRoutines().empty())
    {
        scheduler.loadRoutine(library.getRoutines().front(), library.getExercises());
    }
}

VocalTrainerProcessor::~VocalTrainerProcessor()
{
    library.saveDefault();
}

void VocalTrainerProcessor::applyProfileSettings()
{
    const auto& p = library.getProfile();
    Localization::get().setLanguagePreference(p.language);
    library.refreshBuiltInLocalization();

    const float gainLin = juce::Decibels::decibelsToGain(std::clamp(p.inputGainDb, -24.0f, 24.0f));
    inputGainLinear.store(gainLin, std::memory_order_relaxed);
    guideVolume.store(std::clamp(p.guideVolume, 0.0f, 1.0f), std::memory_order_relaxed);
    backingPlayer.setVolume(std::clamp(p.backingVolume, 0.0f, 1.2f));
    monitorDry.store(p.monitorDry, std::memory_order_relaxed);
    inputChannelMode.store(static_cast<int>(p.inputChannelMode), std::memory_order_relaxed);
    scheduler.setProfile(p);
}

void VocalTrainerProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store(sampleRate, std::memory_order_relaxed);
    synth.prepare(sampleRate);
    backingPlayer.prepare(sampleRate, samplesPerBlock);
    takePlayer.prepare(sampleRate, samplesPerBlock);
    const size_t scratchLen = static_cast<size_t>(std::max(1024, samplesPerBlock * 2));
    dryBlockScratch.assign(scratchLen, 0.0f);
    takeScratchL.assign(scratchLen, 0.0f);
    takeScratchR.assign(scratchLen, 0.0f);
    analysisFifo.reset();
    previewFifo.reset();
}

void VocalTrainerProcessor::releaseResources()
{
    synth.reset();
    backingPlayer.releaseResources();
    takePlayer.releaseResources();
}

bool VocalTrainerProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    const auto& inSet = layouts.getMainInputChannelSet();
    if (!inSet.isDisabled() && inSet != juce::AudioChannelSet::mono() && inSet != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void VocalTrainerProcessor::triggerPreviewNote(int midiNote, bool isNoteOn, float velocity)
{
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    previewFifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0)
    {
        previewEvents[static_cast<size_t>(start1)] = PreviewEvent { midiNote, velocity, isNoteOn, false };
        previewFifo.finishedWrite(1);
    }
}

void VocalTrainerProcessor::pushAllNotesOff()
{
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    previewFifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0)
    {
        previewEvents[static_cast<size_t>(start1)] = PreviewEvent { 0, 0.0f, false, true };
        previewFifo.finishedWrite(1);
    }
}

void VocalTrainerProcessor::processPreviewEvents()
{
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    const int avail = previewFifo.getNumReady();
    if (avail <= 0)
        return;

    previewFifo.prepareToRead(avail, start1, size1, start2, size2);
    auto handleRange = [&](int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto& ev = previewEvents[static_cast<size_t>(start + i)];
            if (ev.isAllNotesOff)
                synth.allNotesOff();
            else if (ev.isNoteOn)
                synth.noteOn(ev.midiNote, ev.velocity, false);
            else
                synth.noteOff(ev.midiNote);
        }
    };

    handleRange(start1, size1);
    handleRange(start2, size2);
    previewFifo.finishedRead(size1 + size2);
}

void VocalTrainerProcessor::stopPlayback()
{
    scheduler.stop(nullptr);
    pushAllNotesOff();
}

void VocalTrainerProcessor::repeatCurrentKey()
{
    scheduler.repeatCurrentKey(nullptr);
    pushAllNotesOff();
}

void VocalTrainerProcessor::stepKeyDelta(int delta)
{
    scheduler.stepKeyDelta(delta, nullptr);
    pushAllNotesOff();
}

void VocalTrainerProcessor::stepExerciseDelta(int delta)
{
    scheduler.stepExerciseDelta(delta, nullptr);
    pushAllNotesOff();
}

int VocalTrainerProcessor::readAnalysisSamples(float* dest, int maxSamples)
{
    if (dest == nullptr || maxSamples <= 0)
        return 0;

    const int ready = analysisFifo.getNumReady();
    const int toRead = std::min(ready, maxSamples);
    if (toRead <= 0)
        return 0;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    analysisFifo.prepareToRead(toRead, start1, size1, start2, size2);

    if (size1 > 0)
        std::copy_n(analysisBuffer.data() + start1, size1, dest);
    if (size2 > 0)
        std::copy_n(analysisBuffer.data() + start2, size2, dest + size1);

    analysisFifo.finishedRead(size1 + size2);
    return size1 + size2;
}

void VocalTrainerProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();

    const float gain = inputGainLinear.load(std::memory_order_relaxed);
    const auto chanMode = static_cast<InputChannelMode>(inputChannelMode.load(std::memory_order_relaxed));
    const bool isRec = takeRecorder.isRecording();
    const bool analyzeTakePlayback = takePlayer.isPlaying() && !isRec;

    auto pushToAnalysisFifo = [&](const float* monoData, int count)
    {
        if (count <= 0)
            return;
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        const int freeSpace = analysisFifo.getFreeSpace();
        const int toWrite = std::min(count, freeSpace);
        analysisFifo.prepareToWrite(toWrite, start1, size1, start2, size2);
        if (size1 > 0)
            std::copy_n(monoData, size1, analysisBuffer.data() + start1);
        if (size2 > 0)
            std::copy_n(monoData + size1, size2, analysisBuffer.data() + start2);
        analysisFifo.finishedWrite(size1 + size2);
    };

    // 1. Extract mono dry mic signal for recording + (when not playing a take) live pitch analysis
    float blockPeak = 0.0f;
    if (totalIn > 0 && numSamples > 0)
    {
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (totalIn > 1) ? buffer.getReadPointer(1) : nullptr;
        const int scratchLimit = std::min(numSamples, static_cast<int>(dryBlockScratch.size()));

        for (int i = 0; i < scratchLimit; ++i)
        {
            float s = 0.0f;
            if (chanMode == InputChannelMode::LeftOnly || inR == nullptr)
                s = inL[i];
            else if (chanMode == InputChannelMode::RightOnly)
                s = inR[i];
            else
                s = 0.5f * (inL[i] + inR[i]);
            s *= gain;
            dryBlockScratch[static_cast<size_t>(i)] = s;
            if (!analyzeTakePlayback)
                blockPeak = std::max(blockPeak, std::abs(s));
        }

        if (isRec && scratchLimit > 0)
            takeRecorder.writeMonoSamples(dryBlockScratch.data(), scratchLimit);

        if (!analyzeTakePlayback && scratchLimit > 0)
            pushToAnalysisFifo(dryBlockScratch.data(), scratchLimit);
    }

    // 2. Output routing:
    //    - Standalone: mute mic output unless monitorDry is explicitly toggled on (avoids speaker feedback).
    //    - Plugin (VST3 in Reaper): pass dry vocal straight through pre-FX to downstream vocal chain!
    const bool isStandalone = (wrapperType == wrapperType_Standalone);
    const bool shouldPassDry = (!isStandalone) || monitorDry.load(std::memory_order_relaxed);

    if (!shouldPassDry)
    {
        buffer.clear();
    }
    else if (isStandalone && totalIn > 0 && totalOut > 0)
    {
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (totalIn > 1) ? buffer.getReadPointer(1) : nullptr;
        float* outL = buffer.getWritePointer(0);
        float* outR = (totalOut > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            float s = 0.0f;
            if (chanMode == InputChannelMode::LeftOnly || inR == nullptr)
                s = inL[i];
            else if (chanMode == InputChannelMode::RightOnly)
                s = inR[i];
            else
                s = 0.5f * (inL[i] + inR[i]);
            s *= gain;
            outL[i] = s;
            if (outR != nullptr)
                outR[i] = s;
        }
    }

    // 3. Handle UI piano preview events + external MIDI keyboard
    processPreviewEvents();

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
            synth.noteOn(msg.getNoteNumber(), msg.getFloatVelocity(), false);
        else if (msg.isNoteOff())
            synth.noteOff(msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            synth.allNotesOff();
    }

    // 4. Advance exercise scheduler and mix guide piano + backing track + take playback
    const double sr = currentSampleRate.load(std::memory_order_relaxed);
    scheduler.advance(numSamples, sr, synth);

    if (totalOut > 0)
    {
        float* outL = buffer.getWritePointer(0);
        float* outR = (totalOut > 1) ? buffer.getWritePointer(1) : nullptr;
        synth.renderAndAdd(outL, outR, numSamples, guideVolume.load(std::memory_order_relaxed));
        backingPlayer.renderAndAdd(outL, outR, numSamples);

        if (takePlayer.isPlaying())
        {
            const int n = std::min(numSamples, static_cast<int>(takeScratchL.size()));
            std::fill_n(takeScratchL.data(), n, 0.0f);
            std::fill_n(takeScratchR.data(), n, 0.0f);
            takePlayer.renderAndAdd(takeScratchL.data(), takeScratchR.data(), n);

            for (int i = 0; i < n; ++i)
            {
                const float l = takeScratchL[static_cast<size_t>(i)];
                const float r = takeScratchR[static_cast<size_t>(i)];
                outL[i] += l;
                if (outR != nullptr)
                    outR[i] += r;

                if (analyzeTakePlayback)
                {
                    const float mono = 0.5f * (l + r);
                    dryBlockScratch[static_cast<size_t>(i)] = mono;
                    blockPeak = std::max(blockPeak, std::abs(mono));
                }
            }

            if (analyzeTakePlayback && n > 0)
                pushToAnalysisFifo(dryBlockScratch.data(), n);
        }
    }

    // Smooth peak release for UI meter
    const float prevPeak = inputPeakLevel.load(std::memory_order_relaxed);
    const float nextPeak = (blockPeak >= prevPeak) ? blockPeak : (prevPeak * 0.88f + blockPeak * 0.12f);
    inputPeakLevel.store(nextPeak, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* VocalTrainerProcessor::createEditor()
{
    return new VocalTrainerEditor(*this);
}

void VocalTrainerProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // Save user profile cleanly into DAW project state when loaded as VST3
    const auto json = juce::JSON::toString(profileToVar(library.getProfile()), false);
    destData.append(json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void VocalTrainerProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    const auto text = juce::String::fromUTF8(static_cast<const char*>(data), sizeInBytes);
    const auto parsed = juce::JSON::parse(text);
    if (parsed.isObject())
    {
        library.setProfile(profileFromVar(parsed));
        applyProfileSettings();
    }
}

} // namespace vt

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new vt::VocalTrainerProcessor();
}
