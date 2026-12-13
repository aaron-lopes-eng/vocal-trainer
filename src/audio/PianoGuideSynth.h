#pragma once

#include <array>
#include <cstddef>

namespace vt
{

// Warm, ear-friendly polyphonic piano synthesizer for vocal exercise guidance
// and interactive keyboard previewing. Designed for audio-thread safety (zero allocations).
class PianoGuideSynth
{
public:
    PianoGuideSynth();

    void prepare(double sampleRate);
    void reset();

    void noteOn(int midiNote, float velocity = 0.75f, bool allowGlide = false);
    void glideActiveTo(int targetMidiNote, double glideSeconds);
    void noteOff(int midiNote);
    void allNotesOff();

    // Renders mono-to-stereo piano output (accumulates into left/right buffers)
    void renderAndAdd(float* leftOut, float* rightOut, int numSamples, float gain) noexcept;

private:
    static constexpr size_t kMaxVoices = 16;

    struct Voice
    {
        bool active = false;
        bool releasing = false;
        int midiNote = 60;
        double currentMidi = 60.0;
        double targetMidi = 60.0;
        double glideRateMidiPerSample = 0.0;

        double phase = 0.0;
        double ageSeconds = 0.0;
        double releaseEnv = 1.0;
        float velocity = 0.75f;
        uint64_t startOrder = 0;
    };

    std::array<Voice, kMaxVoices> voices {};
    double sampleRate = 48000.0;
    uint64_t orderCounter = 0;

    Voice* findVoiceForNote(int midiNote) noexcept;
    Voice* allocateVoice() noexcept;
};

} // namespace vt
