#include "PianoGuideSynth.h"
#include "../model/VocalModels.h"
#include <algorithm>
#include <cmath>

namespace vt
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
}

PianoGuideSynth::PianoGuideSynth()
{
    prepare(48000.0);
}

void PianoGuideSynth::prepare(double sr)
{
    sampleRate = std::max(8000.0, sr);
    reset();
}

void PianoGuideSynth::reset()
{
    for (auto& v : voices)
        v = Voice{};
    orderCounter = 0;
}

PianoGuideSynth::Voice* PianoGuideSynth::findVoiceForNote(int midiNote) noexcept
{
    for (auto& v : voices)
        if (v.active && !v.releasing && v.midiNote == midiNote)
            return &v;
    return nullptr;
}

PianoGuideSynth::Voice* PianoGuideSynth::allocateVoice() noexcept
{
    for (auto& v : voices)
        if (!v.active)
            return &v;

    // Steal oldest releasing voice first, otherwise oldest overall
    Voice* oldestReleasing = nullptr;
    Voice* oldestAny = &voices[0];
    for (auto& v : voices)
    {
        if (v.releasing && (oldestReleasing == nullptr || v.startOrder < oldestReleasing->startOrder))
            oldestReleasing = &v;
        if (v.startOrder < oldestAny->startOrder)
            oldestAny = &v;
    }
    return oldestReleasing != nullptr ? oldestReleasing : oldestAny;
}

void PianoGuideSynth::noteOn(int midiNote, float velocity, bool allowGlide)
{
    const int clampedMidi = std::clamp(midiNote, 21, 108);

    if (allowGlide)
    {
        // Reuse most recent active non-releasing voice if gliding
        Voice* latest = nullptr;
        for (auto& v : voices)
            if (v.active && !v.releasing && (latest == nullptr || v.startOrder > latest->startOrder))
                latest = &v;

        if (latest != nullptr)
        {
            latest->midiNote = clampedMidi;
            latest->targetMidi = static_cast<double>(clampedMidi);
            latest->glideRateMidiPerSample = (latest->targetMidi - latest->currentMidi) / (sampleRate * 0.28);
            latest->velocity = std::clamp(velocity, 0.05f, 1.0f);
            return;
        }
    }

    // Re-trigger gracefully if same note is already sounding
    if (auto* existing = findVoiceForNote(clampedMidi))
        existing->releasing = true;

    Voice* v = allocateVoice();
    v->active = true;
    v->releasing = false;
    v->midiNote = clampedMidi;
    v->currentMidi = static_cast<double>(clampedMidi);
    v->targetMidi = static_cast<double>(clampedMidi);
    v->glideRateMidiPerSample = 0.0;
    v->phase = 0.0;
    v->ageSeconds = 0.0;
    v->releaseEnv = 1.0;
    v->velocity = std::clamp(velocity, 0.05f, 1.0f);
    v->startOrder = ++orderCounter;
}

void PianoGuideSynth::glideActiveTo(int targetMidiNote, double glideSeconds)
{
    const double clampedTarget = static_cast<double>(std::clamp(targetMidiNote, 21, 108));
    const double samples = std::max(1.0, sampleRate * std::max(0.03, glideSeconds));

    for (auto& v : voices)
    {
        if (v.active && !v.releasing)
        {
            v.midiNote = static_cast<int>(clampedTarget);
            v.targetMidi = clampedTarget;
            v.glideRateMidiPerSample = (clampedTarget - v.currentMidi) / samples;
        }
    }
}

void PianoGuideSynth::noteOff(int midiNote)
{
    for (auto& v : voices)
        if (v.active && v.midiNote == midiNote)
            v.releasing = true;
}

void PianoGuideSynth::allNotesOff()
{
    for (auto& v : voices)
        if (v.active)
            v.releasing = true;
}

void PianoGuideSynth::renderAndAdd(float* leftOut, float* rightOut, int numSamples, float gain) noexcept
{
    if (numSamples <= 0 || gain <= 0.0001f)
        return;

    const double invSr = 1.0 / sampleRate;
    const double releaseDecay = std::exp(-invSr / 0.065); // ~65ms warm damper release
    const double attackTime = 0.005;                      // 5ms soft hammer onset

    for (int s = 0; s < numSamples; ++s)
    {
        double mixL = 0.0;
        double mixR = 0.0;

        for (auto& v : voices)
        {
            if (!v.active)
                continue;

            // Update glide if active
            if (v.glideRateMidiPerSample != 0.0)
            {
                v.currentMidi += v.glideRateMidiPerSample;
                if ((v.glideRateMidiPerSample > 0.0 && v.currentMidi >= v.targetMidi) ||
                    (v.glideRateMidiPerSample < 0.0 && v.currentMidi <= v.targetMidi))
                {
                    v.currentMidi = v.targetMidi;
                    v.glideRateMidiPerSample = 0.0;
                }
            }

            const double freq = midiToHz(v.currentMidi);
            const double dPhase = kTwoPi * freq * invSr;
            v.phase += dPhase;
            if (v.phase >= kTwoPi)
                v.phase -= kTwoPi;

            // Pitch-dependent decay (lower strings sustain slightly longer)
            const double pitchFactor = std::clamp((72.0 - v.currentMidi) / 36.0, -0.5, 1.0);
            const double fundDecay = std::exp(-v.ageSeconds / (1.8 + 0.7 * pitchFactor));
            const double brightDecay = std::exp(-v.ageSeconds / (0.45 + 0.15 * pitchFactor));
            const double shimmerDecay = std::exp(-v.ageSeconds / 0.16);

            const double attack = (v.ageSeconds < attackTime) ? (v.ageSeconds / attackTime) : 1.0;

            if (v.releasing)
            {
                v.releaseEnv *= releaseDecay;
                if (v.releaseEnv < 0.0005)
                {
                    v.active = false;
                    continue;
                }
            }

            if (fundDecay < 0.001)
            {
                v.active = false;
                continue;
            }

            // Warm electric/acoustic piano partial recipe
            const double p1 = std::sin(v.phase);
            const double p2 = std::sin(2.0 * v.phase);
            const double p3 = std::sin(3.0 * v.phase);
            const double p4 = std::sin(4.0 * v.phase);
            const double p5 = std::sin(5.0 * v.phase);

            const double tone = (1.00 * p1 * fundDecay)
                              + (0.40 * p2 * (0.45 * fundDecay + 0.55 * brightDecay))
                              + (0.18 * p3 * brightDecay)
                              + (0.08 * p4 * shimmerDecay)
                              + (0.03 * p5 * shimmerDecay);

            const double sample = tone * attack * v.releaseEnv * static_cast<double>(v.velocity) * 0.24;

            // Gentle piano stereo spread (lower notes slightly left, higher slightly right)
            const double pan = std::clamp((v.currentMidi - 60.0) / 48.0, -0.35, 0.35);
            const double gainL = 0.5 * (1.0 - pan) + 0.5;
            const double gainR = 0.5 * (1.0 + pan) + 0.5;

            mixL += sample * gainL;
            mixR += sample * gainR;

            v.ageSeconds += invSr;
        }

        // Gentle soft clip so chords stay clean and warm
        const float outL = static_cast<float>(std::tanh(mixL * static_cast<double>(gain)));
        const float outR = static_cast<float>(std::tanh(mixR * static_cast<double>(gain)));

        if (leftOut != nullptr)
            leftOut[s] += outL;
        if (rightOut != nullptr)
            rightOut[s] += outR;
    }
}

} // namespace vt
