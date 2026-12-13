#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include "../audio/ExerciseScheduler.h"
#include "../audio/BackingTrackPlayer.h"
#include "SongPracticePanel.h"
#include "TakesPanel.h"
#include <functional>
#include <memory>

namespace vt
{

class RoutineSidebar final : public juce::Component
{
public:
    RoutineSidebar(PresetLibrary& lib, BackingTrackPlayer& backingPlayer, BackingTrackPlayer& takePlayer);

    void refreshFromLibrary();
    void refreshLanguage();
    void updateActiveState(const SchedulerSnapshot& snap,
                           const BackingTrackSnapshot& songSnap,
                           const BackingTrackSnapshot& takeSnap);

    bool isInSongMode() const noexcept { return activeTab == Tab::Songs; }
    void selectSongsTab();
    void selectTakesTab();

    SongPracticePanel& getSongPanel() noexcept { return *songPanel; }
    TakesPanel& getTakesPanel() noexcept { return *takesPanel; }

    std::function<void(const juce::String& routineId)> onRoutineSelected;
    std::function<void(int stepIndex)> onRoutineStepClicked;
    std::function<void(const juce::String& exerciseId)> onExerciseSelected;
    std::function<void()> onSongModeSelected;
    std::function<void()> onFreeSingSelected;
    std::function<void()> onOpenCustomEditor;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum class Tab { WarmUps = 0, Exercises = 1, Songs = 2, Takes = 3, Free = 4 };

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

    PresetLibrary& library;
    Tab activeTab = Tab::WarmUps;

    juce::String selectedRoutineId;
    juce::String selectedExerciseId;
    int activePlayingStepIndex = -1;
    bool isPlayingRoutine = false;

    juce::TextButton tabWarmUps;
    juce::TextButton tabExercises;
    juce::TextButton tabSongs;
    juce::TextButton tabTakes;
    juce::TextButton tabFree;

    RoutineListModel routineModel { *this };
    StepListModel stepModel { *this };
    ExerciseListModel exerciseModel { *this };

    juce::ListBox routineList { "Routines", &routineModel };
    juce::ListBox stepList { "RoutineSteps", &stepModel };
    juce::ListBox exerciseList { "Exercises", &exerciseModel };

    juce::Label routinesHeader;
    juce::Label stepsHeader;
    juce::Label exercisesHeader;
    juce::Label freeInfoLabel;

    std::unique_ptr<SongPracticePanel> songPanel;
    std::unique_ptr<TakesPanel> takesPanel;

    juce::TextButton addCustomButton;

    void setTab(Tab t, bool notify);
};

} // namespace vt
