#include "PitchDetector.h"
#include "../model/VocalModels.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace vt
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
}

void PitchDetector::Biquad::setHighPass(double sr, double cutoffHz, double q)
{
    const double w0 = 2.0 * kPi * std::clamp(cutoffHz, 10.0, sr * 0.45) / sr;
    const double cosW0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;

    b0 = ((1.0 + cosW0) * 0.5) / a0;
    b1 = (-(1.0 + cosW0)) / a0;
    b2 = ((1.0 + cosW0) * 0.5) / a0;
    a1 = (-2.0 * cosW0) / a0;
    a2 = (1.0 - alpha) / a0;
}

void PitchDetector::Biquad::setLowPass(double sr, double cutoffHz, double q)
{
    const double w0 = 2.0 * kPi * std::clamp(cutoffHz, 10.0, sr * 0.45) / sr;
    const double cosW0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;

    b0 = ((1.0 - cosW0) * 0.5) / a0;
    b1 = (1.0 - cosW0) / a0;
    b2 = ((1.0 - cosW0) * 0.5) / a0;
    a1 = (-2.0 * cosW0) / a0;
    a2 = (1.0 - alpha) / a0;
}

float PitchDetector::Biquad::process(float x) noexcept
{
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return static_cast<float>(y);
}

PitchDetector::PitchDetector(size_t winSize)
    : windowSize(std::max<size_t>(512, winSize))
{
    filtered.resize(windowSize, 0.0f);
    nsdf.resize(windowSize / 2, 0.0f);
    prepare(48000.0);
}

void PitchDetector::prepare(double sr)
{
    sampleRate = std::max(8000.0, sr);
    hpFilter.setHighPass(sampleRate, 45.0);
    lpFilter.setLowPass(sampleRate, 1800.0);
    reset();
}

void PitchDetector::reset()
{
    hpFilter.reset();
    lpFilter.reset();
    voicedStreak = 0;
    midiHistory = { 0.0, 0.0, 0.0 };
}

void PitchDetector::setFrequencyRange(double minHz, double maxHz) noexcept
{
    minFreqHz = std::clamp(minHz, 40.0, 1000.0);
    maxFreqHz = std::clamp(maxHz, minFreqHz + 50.0, 4000.0);
}

PitchResult PitchDetector::processBlock(const float* samples, size_t numSamples)
{
    PitchResult result;
    if (samples == nullptr || numSamples < windowSize)
        return result;

    const float* src = samples + (numSamples - windowSize);

    // 1. Compute raw RMS for noise gate and remove DC
    double mean = 0.0;
    for (size_t i = 0; i < windowSize; ++i)
        mean += src[i];
    mean /= static_cast<double>(windowSize);

    double energy = 0.0;
    for (size_t i = 0; i < windowSize; ++i)
    {
        const double centered = src[i] - mean;
        energy += centered * centered;
    }

    const double rms = std::sqrt(energy / static_cast<double>(windowSize));
    result.rmsDb = (rms > 1e-9) ? static_cast<float>(20.0 * std::log10(rms)) : -100.0f;

    if (result.rmsDb < noiseGateDb)
    {
        voicedStreak = 0;
        return result;
    }

    // 2. Remove DC and apply zero-phase symmetric 5-tap FIR smoothing to tame
    //    high-frequency sibilance with zero IIR startup transient or phase distortion.
    for (size_t i = 0; i < windowSize; ++i)
    {
        auto at = [&](int idx) -> double
        {
            const int c = std::clamp(idx, 0, static_cast<int>(windowSize) - 1);
            return static_cast<double>(src[static_cast<size_t>(c)]) - mean;
        };
        const int k = static_cast<int>(i);
        const double y = 0.10 * at(k - 2) + 0.20 * at(k - 1) + 0.40 * at(k)
                       + 0.20 * at(k + 1) + 0.10 * at(k + 2);
        filtered[i] = static_cast<float>(y);
    }

    // 3. Compute Normalized Square Difference Function (NSDF) for valid vocal lags
    const size_t minLag = std::max<size_t>(8, static_cast<size_t>(std::floor(sampleRate / maxFreqHz)));
    const size_t maxLag = std::min<size_t>((windowSize / 2) - 2,
                                           static_cast<size_t>(std::ceil(sampleRate / minFreqHz)));

    if (maxLag <= minLag + 2)
        return result;

    // Prefix sum of squares for fast denominator computation
    std::vector<double> cumSq(windowSize + 1, 0.0);
    for (size_t i = 0; i < windowSize; ++i)
        cumSq[i + 1] = cumSq[i] + static_cast<double>(filtered[i]) * filtered[i];

    std::fill(nsdf.begin(), nsdf.end(), 0.0f);

    for (size_t tau = 0; tau <= maxLag + 1; ++tau)
    {
        const size_t n = windowSize - tau;
        double acf = 0.0;
        const float* a = filtered.data();
        const float* b = filtered.data() + tau;
        for (size_t j = 0; j < n; ++j)
            acf += static_cast<double>(a[j]) * b[j];

        const double m = cumSq[n] + (cumSq[windowSize] - cumSq[tau]);
        nsdf[tau] = (m > 1e-12) ? static_cast<float>((2.0 * acf) / m) : 0.0f;
    }

    // 4. Find key maxima (highest peak in each positive lobe after first negative zero-crossing)
    struct Peak
    {
        size_t lag = 0;
        float val = 0.0f;
    };

    std::vector<Peak> keyMaxima;
    keyMaxima.reserve(16);

    size_t tau = 1;
    // Skip initial positive lobe around lag 0
    while (tau < maxLag && nsdf[tau] > 0.0f)
        ++tau;

    while (tau < maxLag)
    {
        // Advance through negative region
        while (tau < maxLag && nsdf[tau] <= 0.0f)
            ++tau;

        if (tau >= maxLag)
            break;

        // Scan positive lobe for its maximum
        size_t bestLag = tau;
        float bestVal = nsdf[tau];
        while (tau < maxLag && nsdf[tau] > 0.0f)
        {
            if (nsdf[tau] > bestVal)
            {
                bestVal = nsdf[tau];
                bestLag = tau;
            }
            ++tau;
        }

        if (bestLag >= minLag && bestLag <= maxLag)
            keyMaxima.push_back({ bestLag, bestVal });
    }

    if (keyMaxima.empty())
    {
        voicedStreak = 0;
        return result;
    }

    // Highest overall peak determines clarity
    float globalMax = 0.0f;
    for (const auto& p : keyMaxima)
        globalMax = std::max(globalMax, p.val);

    result.clarity = std::clamp(globalMax, 0.0f, 1.0f);
    if (globalMax < clarityThreshold)
    {
        voicedStreak = 0;
        return result;
    }

    // MPM cutoff: choose the FIRST key maximum >= k * globalMax (prevents octave-down errors)
    constexpr float kMpmCutoff = 0.90f;
    const float peakThreshold = kMpmCutoff * globalMax;
    Peak chosen = keyMaxima.front();
    for (const auto& p : keyMaxima)
    {
        if (p.val >= peakThreshold)
        {
            chosen = p;
            break;
        }
    }

    // 5. Parabolic interpolation around chosen lag for sub-cent precision
    double refinedLag = static_cast<double>(chosen.lag);
    if (chosen.lag > 1 && chosen.lag + 1 < nsdf.size())
    {
        const double y0 = nsdf[chosen.lag - 1];
        const double y1 = nsdf[chosen.lag];
        const double y2 = nsdf[chosen.lag + 1];
        const double denom = 2.0 * (2.0 * y1 - y0 - y2);
        if (std::abs(denom) > 1e-12)
        {
            const double delta = (y2 - y0) / denom;
            refinedLag += std::clamp(delta, -0.5, 0.5);
        }
    }

    const double freq = sampleRate / refinedLag;
    if (freq < minFreqHz || freq > maxFreqHz)
    {
        voicedStreak = 0;
        return result;
    }

    double midi = hzToMidi(freq);

    // 6. 3-frame median filter on MIDI pitch to remove isolated consonant/octave blips
    midiHistory[static_cast<size_t>(voicedStreak % 3)] = midi;
    ++voicedStreak;

    if (voicedStreak >= 3)
    {
        std::array<double, 3> sorted = midiHistory;
        std::sort(sorted.begin(), sorted.end());
        midi = sorted[1];
    }

    const int nearest = static_cast<int>(std::round(midi));
    result.voiced = true;
    result.midiNote = midi;
    result.frequencyHz = midiToHz(midi);
    result.nearestMidiNote = nearest;
    result.centsOff = (midi - static_cast<double>(nearest)) * 100.0;
    return result;
}

} // namespace vt
