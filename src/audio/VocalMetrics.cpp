#include "VocalMetrics.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace vt
{

void VocalMetrics::resetSession()
{
    totalVoicedFrames = 0;
    inTuneFrames = 0;
    sumSignedCents = 0.0;
    vibratoWindow.clear();
    latest = VocalMetricsSnapshot{};
}

void VocalMetrics::pushMeasurement(double timeSec, const PitchResult& pitch, bool hasTarget, double targetMidi)
{
    if (!pitch.voiced)
    {
        vibratoWindow.clear();
        latest.vibratoActive = false;
        latest.vibratoRateHz = 0.0;
        latest.vibratoExtentCents = 0.0;
        return;
    }

    const double errCents = hasTarget
                                ? std::clamp((pitch.midiNote - targetMidi) * 100.0, -100.0, 100.0)
                                : pitch.centsOff;

    ++totalVoicedFrames;
    if (std::abs(errCents) <= 15.0)
        ++inTuneFrames;
    sumSignedCents += errCents;

    latest.voicedFrames = totalVoicedFrames;
    latest.inTunePercent = (100.0 * static_cast<double>(inTuneFrames)) / static_cast<double>(totalVoicedFrames);
    latest.avgBiasCents = sumSignedCents / static_cast<double>(totalVoicedFrames);

    // Reset vibrato buffer if singer jumped to a different note (> 1.4 semitones jump)
    if (!vibratoWindow.empty())
    {
        const double jump = std::abs(pitch.midiNote - vibratoWindow.back().midiNote);
        const double dt = timeSec - vibratoWindow.back().timeSec;
        if (jump > 1.4 || dt > 0.15 || dt < 0.0)
            vibratoWindow.clear();
    }

    vibratoWindow.push_back({ timeSec, pitch.midiNote });
    while (!vibratoWindow.empty() && (timeSec - vibratoWindow.front().timeSec) > 1.35)
        vibratoWindow.pop_front();

    analyzeVibrato();
}

void VocalMetrics::analyzeVibrato()
{
    latest.vibratoActive = false;
    latest.vibratoRateHz = 0.0;
    latest.vibratoExtentCents = 0.0;

    if (vibratoWindow.size() < 24)
        return;

    const double spanSec = vibratoWindow.back().timeSec - vibratoWindow.front().timeSec;
    if (spanSec < 0.50)
        return;

    // 1. Compute mean MIDI pitch and centered deviations in cents
    double meanMidi = 0.0;
    for (const auto& s : vibratoWindow)
        meanMidi += s.midiNote;
    meanMidi /= static_cast<double>(vibratoWindow.size());

    std::vector<double> devCents(vibratoWindow.size());
    double sumSq = 0.0;
    for (size_t i = 0; i < vibratoWindow.size(); ++i)
    {
        const double d = (vibratoWindow[i].midiNote - meanMidi) * 100.0;
        devCents[i] = d;
        sumSq += d * d;
    }

    // RMS -> approximate sinusoidal peak amplitude (sqrt(2) * RMS)
    const double rms = std::sqrt(sumSq / static_cast<double>(devCents.size()));
    const double estExtent = rms * 1.41421356;

    // Require meaningful vocal vibrato depth (>= 15 ct, <= 160 ct)
    if (estExtent < 15.0 || estExtent > 160.0)
        return;

    // 2. Count clean upward zero-crossings with hysteresis to estimate vibrato rate (Hz)
    const double hyst = estExtent * 0.25;
    std::vector<double> upCrossTimes;
    int state = 0; // -1 below -hyst, +1 above +hyst

    for (size_t i = 0; i < devCents.size(); ++i)
    {
        if (state <= 0 && devCents[i] >= hyst)
        {
            if (state == -1)
                upCrossTimes.push_back(vibratoWindow[i].timeSec);
            state = 1;
        }
        else if (state >= 0 && devCents[i] <= -hyst)
        {
            state = -1;
        }
    }

    if (upCrossTimes.size() < 2)
        return;

    const double totalCycleTime = upCrossTimes.back() - upCrossTimes.front();
    const int numCycles = static_cast<int>(upCrossTimes.size()) - 1;
    if (totalCycleTime <= 0.1 || numCycles <= 0)
        return;

    const double rateHz = static_cast<double>(numCycles) / totalCycleTime;
    if (rateHz >= 3.5 && rateHz <= 8.5)
    {
        latest.vibratoActive = true;
        latest.vibratoRateHz = rateHz;
        latest.vibratoExtentCents = estExtent;
    }
}

} // namespace vt
