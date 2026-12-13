#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include "../audio/ExerciseScheduler.h"
#include <functional>

namespace vt
{

class RoutineSidebar final : public juce::Component
{
public:
    explicit RoutineSidebar(const PresetLibrary& lib);

    void refreshFromLibrary();
    void refreshLanguage();
    void updateActiveState(const SchedulerSnapshot& snap);

    std::function<void(const juce::String& routineId)> onRoutineSelected;
    std::function<void(int stepIndex)> onRoutineStepClicked;
    std::function<void(const juce::String& exerciseId)> onExerciseSelected;
    std::function<void()> onFreeSingSelected;
    std::function<void()> onOpenCustomEditor;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum class Tab { WarmUps = 0, Exercises = 1, Free = 2 };

    struct RoutineListModel final : public juce::ListBoxModel
    {
        RoutineSidebar& owner;
        explicit RoutineListModel(RoutineSidebar& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    struct StepListModel final : public juce::ListBoxModel
    {
        RoutineSidebar& owner;
        explicit StepListModel(RoutineSidebar& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    struct ExerciseListModel final : public juce::ListBoxModel
    {
        RoutineSidebar& owner;
        explicit ExerciseListModel(RoutineSidebar& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    const PresetLibrary& library;
    Tab activeTab = Tab::WarmUps;

    juce::String selectedRoutineId;
    juce::String selectedExerciseId;
    int activePlayingStepIndex = -1;
    bool isPlayingRoutine = false;

    juce::TextButton tabWarmUps { "Warm-Ups" };
    juce::TextButton tabExercises { "Exercises" };
    juce::TextButton tabFree { "Free" };

    RoutineListModel routineModel { *this };
    StepListModel stepModel { *this };
    ExerciseListModel exerciseModel { *this };

    juce::ListBox routineList { "Routines", &routineModel };
    juce::ListBox stepList { "RoutineSteps", &stepModel };
    juce::ListBox exerciseList { "Exercises", &exerciseModel };

    juce::Label routinesHeader { {}, "WARM-UP ROUTINES" };
    juce::Label stepsHeader { {}, "ROUTINE STEPS" };
    juce::Label exercisesHeader { {}, "ALL EXERCISES" };
    juce::Label freeInfoLabel;

    juce::TextButton addCustomButton { "+ Custom Exercise / Routine" };

    void setTab(Tab t, bool notify);
};

} // namespace vt
