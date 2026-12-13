#include "RoutineSidebar.h"
#include "Theme.h"
#include "../model/Localization.h"

namespace vt
{

RoutineSidebar::RoutineSidebar(PresetLibrary& lib, BackingTrackPlayer& backingPlayer, BackingTrackPlayer& takePlayer)
    : library(lib)
{
    selectedRoutineId = library.getProfile().lastSelectedRoutineId;

    auto setupTab = [&](juce::TextButton& b, Tab t)
    {
        b.onClick = [this, t] { setTab(t, true); };
        addAndMakeVisible(b);
    };
    setupTab(tabWarmUps, Tab::WarmUps);
    setupTab(tabExercises, Tab::Exercises);
    setupTab(tabSongs, Tab::Songs);
    setupTab(tabTakes, Tab::Takes);
    setupTab(tabFree, Tab::Free);

    auto setupHeader = [&](juce::Label& lbl)
    {
        lbl.setFont(theme::makeFont(10.5f, true));
        lbl.setColour(juce::Label::textColourId, theme::textSecondary);
        addAndMakeVisible(lbl);
    };
    setupHeader(routinesHeader);
    setupHeader(stepsHeader);
    setupHeader(exercisesHeader);

    routineList.setRowHeight(44);
    routineList.setOutlineThickness(1);
    addAndMakeVisible(routineList);

    stepList.setRowHeight(36);
    stepList.setOutlineThickness(1);
    addAndMakeVisible(stepList);

    exerciseList.setRowHeight(42);
    exerciseList.setOutlineThickness(1);
    addAndMakeVisible(exerciseList);

    freeInfoLabel.setFont(theme::makeFont(12.5f));
    freeInfoLabel.setColour(juce::Label::textColourId, theme::textSecondary);
    freeInfoLabel.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(freeInfoLabel);

    songPanel = std::make_unique<SongPracticePanel>(library, backingPlayer);
    addAndMakeVisible(*songPanel);

    takesPanel = std::make_unique<TakesPanel>(library, takePlayer);
    addAndMakeVisible(*takesPanel);

    addCustomButton.onClick = [this]
    {
        if (onOpenCustomEditor)
            onOpenCustomEditor();
    };
    addAndMakeVisible(addCustomButton);

    refreshLanguage();
    setTab(Tab::WarmUps, false);
    refreshFromLibrary();
}

void RoutineSidebar::selectSongsTab()
{
    setTab(Tab::Songs, true);
}

void RoutineSidebar::selectTakesTab()
{
    setTab(Tab::Takes, false);
}

void RoutineSidebar::refreshLanguage()
{
    tabWarmUps.setButtonText(tr("tab.warmups"));
    tabExercises.setButtonText(tr("tab.exercises"));
    tabSongs.setButtonText(tr("tab.songs"));
    tabTakes.setButtonText(tr("tab.takes"));
    tabFree.setButtonText(tr("tab.free"));
    routinesHeader.setText(tr("hdr.warmups"), juce::dontSendNotification);
    stepsHeader.setText(tr("hdr.routineSteps"), juce::dontSendNotification);
    exercisesHeader.setText(tr("hdr.allExercises"), juce::dontSendNotification);
    freeInfoLabel.setText(tr("free.info"), juce::dontSendNotification);
    addCustomButton.setButtonText(tr("btn.addCustom"));
    songPanel->refreshLanguage();
    takesPanel->refreshLanguage();
    refreshFromLibrary();
}

void RoutineSidebar::setTab(Tab t, bool notify)
{
    activeTab = t;
    tabWarmUps.setToggleState(t == Tab::WarmUps, juce::dontSendNotification);
    tabExercises.setToggleState(t == Tab::Exercises, juce::dontSendNotification);
    tabSongs.setToggleState(t == Tab::Songs, juce::dontSendNotification);
    tabTakes.setToggleState(t == Tab::Takes, juce::dontSendNotification);
    tabFree.setToggleState(t == Tab::Free, juce::dontSendNotification);

    const bool showWarmUps = (t == Tab::WarmUps);
    const bool showEx      = (t == Tab::Exercises);
    const bool showSongs   = (t == Tab::Songs);
    const bool showTakes   = (t == Tab::Takes);
    const bool showFree    = (t == Tab::Free);

    routinesHeader.setVisible(showWarmUps);
    routineList.setVisible(showWarmUps);
    stepsHeader.setVisible(showWarmUps);
    stepList.setVisible(showWarmUps);

    exercisesHeader.setVisible(showEx);
    exerciseList.setVisible(showEx);

    songPanel->setVisible(showSongs);
    takesPanel->setVisible(showTakes);
    freeInfoLabel.setVisible(showFree);
    addCustomButton.setVisible(showWarmUps || showEx);

    if (notify)
    {
        if (t == Tab::Free && onFreeSingSelected)
        {
            onFreeSingSelected();
        }
        else if (t == Tab::Songs && onSongModeSelected)
        {
            onSongModeSelected();
        }
        else if (t == Tab::WarmUps && onRoutineSelected)
        {
            if (selectedRoutineId.isEmpty() && !library.getRoutines().empty())
                selectedRoutineId = library.getRoutines().front().id;
            if (selectedRoutineId.isNotEmpty())
                onRoutineSelected(selectedRoutineId);
        }
        else if (t == Tab::Exercises && onExerciseSelected)
        {
            if (selectedExerciseId.isEmpty() && !library.getExercises().empty())
                selectedExerciseId = library.getExercises().front().id;
            if (selectedExerciseId.isNotEmpty())
                onExerciseSelected(selectedExerciseId);
        }
    }

    resized();
    repaint();
}

void RoutineSidebar::refreshFromLibrary()
{
    if (library.findRoutine(selectedRoutineId) == nullptr && !library.getRoutines().empty())
        selectedRoutineId = library.getRoutines().front().id;
    if (library.findExercise(selectedExerciseId) == nullptr && !library.getExercises().empty())
        selectedExerciseId = library.getExercises().front().id;

    routineList.updateContent();
    stepList.updateContent();
    exerciseList.updateContent();
    songPanel->refreshSongList();
    takesPanel->refreshTakesList();

    const auto& routines = library.getRoutines();
    for (size_t i = 0; i < routines.size(); ++i)
    {
        if (routines[i].id == selectedRoutineId)
        {
            routineList.selectRow(static_cast<int>(i), false, true);
            break;
        }
    }

    repaint();
}

void RoutineSidebar::updateActiveState(const SchedulerSnapshot& snap,
                                       const BackingTrackSnapshot& songSnap,
                                       const BackingTrackSnapshot& takeSnap)
{
    const bool nowPlayingRoutine = (snap.mode == PracticeMode::Routine);
    const int newStep = nowPlayingRoutine ? snap.exerciseIndex : -1;
    if (newStep != activePlayingStepIndex || nowPlayingRoutine != isPlayingRoutine)
    {
        activePlayingStepIndex = newStep;
        isPlayingRoutine = nowPlayingRoutine;
        stepList.repaint();
    }

    songPanel->updatePlaybackState(songSnap);
    takesPanel->updatePlaybackState(takeSnap);
}

void RoutineSidebar::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgPanel);
    g.setColour(theme::borderSubtle);
    g.drawVerticalLine(getWidth() - 1, 0.0f, static_cast<float>(getHeight()));
}

void RoutineSidebar::resized()
{
    auto area = getLocalBounds().reduced(10, 10);

    // 2-row tab bar (clean fit for both English and Portuguese labels)
    auto tabRow1 = area.removeFromTop(27);
    const int tab3W = tabRow1.getWidth() / 3;
    tabWarmUps.setBounds(tabRow1.removeFromLeft(tab3W).reduced(1, 0));
    tabExercises.setBounds(tabRow1.removeFromLeft(tab3W).reduced(1, 0));
    tabSongs.setBounds(tabRow1.reduced(1, 0));

    area.removeFromTop(4);
    auto tabRow2 = area.removeFromTop(26);
    const int tab2W = tabRow2.getWidth() / 2;
    tabTakes.setBounds(tabRow2.removeFromLeft(tab2W).reduced(1, 0));
    tabFree.setBounds(tabRow2.reduced(1, 0));

    area.removeFromTop(10);

    if (activeTab == Tab::WarmUps || activeTab == Tab::Exercises)
    {
        addCustomButton.setBounds(area.removeFromBottom(30));
        area.removeFromBottom(8);
    }

    if (activeTab == Tab::WarmUps)
    {
        routinesHeader.setBounds(area.removeFromTop(18));
        const int routineListH = std::min(210, area.getHeight() / 2);
        routineList.setBounds(area.removeFromTop(routineListH));
        area.removeFromTop(8);
        stepsHeader.setBounds(area.removeFromTop(18));
        stepList.setBounds(area);
    }
    else if (activeTab == Tab::Exercises)
    {
        exercisesHeader.setBounds(area.removeFromTop(18));
        exerciseList.setBounds(area);
    }
    else if (activeTab == Tab::Songs)
    {
        songPanel->setBounds(area);
    }
    else if (activeTab == Tab::Takes)
    {
        takesPanel->setBounds(area);
    }
    else
    {
        freeInfoLabel.setBounds(area.reduced(4, 6));
    }
}

// ----- RoutineListModel -----

int RoutineSidebar::RoutineListModel::getNumRows()
{
    return static_cast<int>(owner.library.getRoutines().size());
}

void RoutineSidebar::RoutineListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& routines = owner.library.getRoutines();
    if (row < 0 || row >= static_cast<int>(routines.size()))
        return;

    const auto& r = routines[static_cast<size_t>(row)];
    const bool isCurrent = (r.id == owner.selectedRoutineId) || selected;

    auto rect = juce::Rectangle<float>(2.0f, 2.0f, static_cast<float>(width - 4), static_cast<float>(height - 4));
    g.setColour(isCurrent ? theme::accentIndigo.withAlpha(0.28f) : theme::bgElevated.withAlpha(0.55f));
    g.fillRoundedRectangle(rect, 6.0f);
    if (isCurrent)
    {
        g.setColour(theme::accentCyan.withAlpha(0.75f));
        g.drawRoundedRectangle(rect, 6.0f, 1.0f);
    }

    auto inner = rect.toNearestInt().reduced(8, 4);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(12.5f, true));
    g.drawText(r.name, inner.removeFromTop(18), juce::Justification::centredLeft, true);

    const double estSec = estimateRoutineDurationSeconds(r, owner.library.getExercises(), owner.library.getProfile());
    const juce::String meta = Localization::get().formatRoutineMeta(estSec, r.steps.size(), r.isBuiltIn);
    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(10.5f));
    g.drawText(meta, inner, juce::Justification::centredLeft, true);
}

void RoutineSidebar::RoutineListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& routines = owner.library.getRoutines();
    if (row < 0 || row >= static_cast<int>(routines.size()))
        return;

    owner.selectedRoutineId = routines[static_cast<size_t>(row)].id;
    owner.stepList.updateContent();
    owner.routineList.repaint();
    if (owner.onRoutineSelected)
        owner.onRoutineSelected(owner.selectedRoutineId);
}

// ----- StepListModel -----

int RoutineSidebar::StepListModel::getNumRows()
{
    const auto* r = owner.library.findRoutine(owner.selectedRoutineId);
    return r != nullptr ? static_cast<int>(r->steps.size()) : 0;
}

void RoutineSidebar::StepListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool /*selected*/)
{
    const auto* r = owner.library.findRoutine(owner.selectedRoutineId);
    if (r == nullptr || row < 0 || row >= static_cast<int>(r->steps.size()))
        return;

    const auto& step = r->steps[static_cast<size_t>(row)];
    const auto* ex = owner.library.findExercise(step.exerciseId);
    const bool isActive = owner.isPlayingRoutine && (row == owner.activePlayingStepIndex);

    auto rect = juce::Rectangle<float>(2.0f, 1.5f, static_cast<float>(width - 4), static_cast<float>(height - 3));
    g.setColour(isActive ? theme::accentCyan.withAlpha(0.18f) : theme::bgDeep.withAlpha(0.65f));
    g.fillRoundedRectangle(rect, 5.0f);
    if (isActive)
    {
        g.setColour(theme::accentCyan);
        g.fillRoundedRectangle(rect.withWidth(3.0f), 1.5f);
    }

    auto inner = rect.toNearestInt().reduced(9, 3);
    const juce::String title = juce::String(row + 1) + ". " + (ex != nullptr ? ex->name : step.exerciseId);
    g.setColour(isActive ? theme::textPrimary : theme::textPrimary.withAlpha(0.85f));
    g.setFont(theme::makeFont(11.5f, isActive));
    g.drawText(title, inner.removeFromTop(16), juce::Justification::centredLeft, true);

    if (ex != nullptr)
    {
        const double dur = estimateExerciseDurationSeconds(*ex, owner.library.getProfile(),
                                                           step.bpmOverride,
                                                           step.rangeTrimLowOverride,
                                                           step.rangeTrimHighOverride);
        const juce::String sub = ex->syllableCue + u8("  ·  ") + formatDuration(dur);
        g.setColour(isActive ? theme::accentCyan : theme::textMuted);
        g.setFont(theme::makeFont(10.0f));
        g.drawText(sub, inner, juce::Justification::centredLeft, true);
    }
}

void RoutineSidebar::StepListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (owner.onRoutineStepClicked)
        owner.onRoutineStepClicked(row);
}

// ----- ExerciseListModel -----

int RoutineSidebar::ExerciseListModel::getNumRows()
{
    return static_cast<int>(owner.library.getExercises().size());
}

void RoutineSidebar::ExerciseListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& exercises = owner.library.getExercises();
    if (row < 0 || row >= static_cast<int>(exercises.size()))
        return;

    const auto& ex = exercises[static_cast<size_t>(row)];
    const bool isCurrent = (ex.id == owner.selectedExerciseId) || selected;

    auto rect = juce::Rectangle<float>(2.0f, 2.0f, static_cast<float>(width - 4), static_cast<float>(height - 4));
    g.setColour(isCurrent ? theme::accentIndigo.withAlpha(0.28f) : theme::bgElevated.withAlpha(0.50f));
    g.fillRoundedRectangle(rect, 6.0f);
    if (isCurrent)
    {
        g.setColour(theme::accentCyan.withAlpha(0.75f));
        g.drawRoundedRectangle(rect, 6.0f, 1.0f);
    }

    auto inner = rect.toNearestInt().reduced(8, 3);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(12.0f, true));
    g.drawText(ex.name, inner.removeFromTop(17), juce::Justification::centredLeft, true);

    const double dur = estimateExerciseDurationSeconds(ex, owner.library.getProfile());
    const juce::String meta = ex.syllableCue + u8("  ·  ") + formatDuration(dur)
                              + (ex.isBuiltIn ? juce::String() : (u8("  ·  ") + tr("meta.custom")));
    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(10.5f));
    g.drawText(meta, inner, juce::Justification::centredLeft, true);
}

void RoutineSidebar::ExerciseListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& exercises = owner.library.getExercises();
    if (row < 0 || row >= static_cast<int>(exercises.size()))
        return;

    owner.selectedExerciseId = exercises[static_cast<size_t>(row)].id;
    owner.exerciseList.repaint();
    if (owner.onExerciseSelected)
        owner.onExerciseSelected(owner.selectedExerciseId);
}

} // namespace vt
