#pragma once

#include "PitchDetector.h"
#include <deque>

namespace vt
{

struct VocalMetricsSnapshot
{
    int voicedFrames = 0;
    double inTunePercent = 0.0;    // % of voiced frames within +-15 cents
    double avgBiasCents = 0.0;     // signed average cents deviation (+ sharp / - flat)
    bool vibratoActive = false;
    double vibratoRateHz = 0.0;    // typically 4.5 - 6.5 Hz
    double vibratoExtentCents = 0.0; // +- cents half-amplitude
};

// Tracks session intonation accuracy, sharp/flat bias, and live vibrato rate & extent.
class VocalMetrics
{
public:
    void resetSession();

    // Push a pitch measurement at timestamp `timeSec`.
    // If `hasTarget` is true, intonation is scored against `targetMidi`; otherwise nearest semitone.
    void pushMeasurement(double timeSec, const PitchResult& pitch, bool hasTarget, double targetMidi);

    VocalMetricsSnapshot getSnapshot() const noexcept { return latest; }

private:
    struct VibSample
    {
        double timeSec = 0.0;
        double midiNote = 0.0;
    };

    int totalVoicedFrames = 0;
    int inTuneFrames = 0;
    double sumSignedCents = 0.0;

    std::deque<VibSample> vibratoWindow;
    VocalMetricsSnapshot latest;

    void analyzeVibrato();
};

} // namespace vt
