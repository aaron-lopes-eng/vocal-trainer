#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../audio/PitchDetector.h"
#include "../audio/ExerciseScheduler.h"
#include "../model/VocalModels.h"
#include <deque>
#include <functional>

namespace vt
{

class PitchGraphComponent final : public juce::Component
{
public:
    PitchGraphComponent();

    void setUserProfile(const UserProfile& profile);
    void pushFrame(double nowSec, const PitchResult& pitch, const SchedulerSnapshot& sched);
    void clearTrace();

    std::function<void(int midiNote, bool isNoteOn)> onPianoKeyTriggered;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct TracePoint
    {
        double timeSec = 0.0;
        double midiNote = 0.0;
        double centsError = 0.0;
        bool voiced = false;
        bool hasTarget = false;
    };

    static constexpr int kPianoWidth = 66;
    static constexpr double kHistorySeconds = 4.6;
    static constexpr double kFutureSeconds = 3.8;

    UserProfile userProfile;
    SchedulerSnapshot latestSched;
    PitchResult latestPitch;
    double latestNowSec = 0.0;

    std::deque<TracePoint> trace;

    // Vertical viewport in continuous MIDI notes
    double centerMidi = 57.0;
    double visibleSemitones = 28.0;
    double manualScrollHoldSec = 0.0;

    // Interactive piano preview tracking
    int pressedPianoMidi = -1;

    float midiToY(double midi, juce::Rectangle<float> graphArea) const noexcept;
    int yToMidi(float y, juce::Rectangle<float> graphArea) const noexcept;
    float relSecToX(double relSec, juce::Rectangle<float> graphArea) const noexcept;

    static bool isBlackKey(int midi) noexcept;
    static juce::Colour colorForCentsError(double absCents, bool hasTarget) noexcept;

    void drawPianoStrip(juce::Graphics& g, juce::Rectangle<float> pianoArea) const;
    void drawGridAndMarkers(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawTargets(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawPitchTrace(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
    void drawExerciseBanner(juce::Graphics& g, juce::Rectangle<float> graphArea) const;
};

} // namespace vt
