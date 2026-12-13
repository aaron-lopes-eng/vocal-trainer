#pragma once

#include <vector>
#include <array>
#include <cstddef>

namespace vt
{

struct PitchResult
{
    bool voiced = false;
    double frequencyHz = 0.0;
    double midiNote = 0.0;
    int nearestMidiNote = 0;
    double centsOff = 0.0;
    float clarity = 0.0f;
    float rmsDb = -100.0f;
};

// Real-time vocal pitch detector using McLeod Pitch Method (MPM / NSDF)
// with vocal bandpass pre-filtering, parabolic peak interpolation, and
// 3-frame median smoothing to suppress octave glitches without smearing vibrato.
class PitchDetector
{
public:
    explicit PitchDetector(size_t windowSize = 2048);

    void prepare(double sampleRate);
    void reset();

    void setNoiseGateDb(float gateDb) noexcept { noiseGateDb = gateDb; }
    void setClarityThreshold(float threshold) noexcept { clarityThreshold = threshold; }
    void setFrequencyRange(double minHz, double maxHz) noexcept;

    size_t getWindowSize() const noexcept { return windowSize; }

    // Analyze a contiguous buffer of `numSamples` (ideally >= windowSize) mono samples.
    // Note: processes the last `windowSize` samples if numSamples > windowSize.
    PitchResult processBlock(const float* samples, size_t numSamples);

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }
        void setHighPass(double sampleRate, double cutoffHz, double q = 0.70710678);
        void setLowPass(double sampleRate, double cutoffHz, double q = 0.70710678);
        float process(float x) noexcept;
    };

    size_t windowSize = 2048;
    double sampleRate = 48000.0;
    double minFreqHz = 65.0;    // ~C2
    double maxFreqHz = 1400.0;  // ~F6
    float noiseGateDb = -46.0f;
    float clarityThreshold = 0.78f;

    std::vector<float> filtered;
    std::vector<float> nsdf;
    Biquad hpFilter;
    Biquad lpFilter;

    // 3-frame median smoothing state for voiced MIDI notes
    std::array<double, 3> midiHistory { 0.0, 0.0, 0.0 };
    int voicedStreak = 0;
};

} // namespace vt
