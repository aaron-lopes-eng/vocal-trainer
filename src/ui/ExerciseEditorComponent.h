#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include <functional>

namespace vt
{

class ExerciseEditorComponent final : public juce::Component
{
public:
    explicit ExerciseEditorComponent(PresetLibrary& lib);

    void refresh();
    void refreshLanguage();

    std::function<void()> onLibraryChanged;
    std::function<void()> onCloseRequested;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum class Tab { Exercises = 0, Routines = 1 };

    struct ExListModel final : public juce::ListBoxModel
    {
        ExerciseEditorComponent& owner;
        explicit ExListModel(ExerciseEditorComponent& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    struct RoutineListModel final : public juce::ListBoxModel
    {
        ExerciseEditorComponent& owner;
        explicit RoutineListModel(ExerciseEditorComponent& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    struct RoutineStepsModel final : public juce::ListBoxModel
    {
        ExerciseEditorComponent& owner;
        explicit RoutineStepsModel(ExerciseEditorComponent& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    PresetLibrary& library;
    Tab activeTab = Tab::Exercises;

    // Header
    juce::TextButton tabExercisesBtn { "Exercises" };
    juce::TextButton tabRoutinesBtn { "Routines" };
    juce::Label statusLabel;
    juce::TextButton closeBtn { "Done (Esc)" };

    // --- Exercises Tab ---
    ExListModel exListModel { *this };
    juce::ListBox exListBox { "EditExercises", &exListModel };
    juce::TextButton exNewBtn { "+ New" };
    juce::TextButton exDupBtn { "Duplicate" };
    juce::TextButton exDelBtn { "Delete" };

    Exercise editingExercise;
    juce::Label exNameLbl { {}, "Exercise Name" };
    juce::TextEditor exNameEdit;
    juce::Label exCueLbl { {}, "Syllable / Sound Cue" };
    juce::TextEditor exCueEdit;
    juce::Label exTipLbl { {}, "Technique Tip / Lesson Note" };
    juce::TextEditor exTipEdit;
    juce::Label exPatternLbl { {}, "Note Pattern (semitones from root, e.g. 0, 2, 4, 5, 7, 5, 4, 2, 0)" };
    juce::TextEditor exPatternEdit;

    juce::TextButton preset5ToneBtn { "5-Tone" };
    juce::TextButton presetOctArpBtn { "Octave Arp" };
    juce::TextButton presetBridgeArpBtn { "10th Arp" };
    juce::TextButton presetDesc5Btn { "Desc 5-Tone" };
    juce::TextButton presetSirenBtn { "Siren" };
    juce::TextButton presetHoldBtn { "Hold" };

    juce::Label exBpmLbl { {}, "Default BPM" };
    juce::Slider exBpmSlider;
    juce::Label exNoteDurLbl { {}, "Note Beats" };
    juce::Slider exNoteDurSlider;
    juce::Label exProgLbl { {}, "Progression" };
    juce::ComboBox exProgBox;
    juce::Label exTrimLbl { {}, "Range Trim (Low / High semitones)" };
    juce::Slider exTrimLowSlider;
    juce::Slider exTrimHighSlider;
    juce::ToggleButton exChordCueToggle { "Play Root Chord Cue" };
    juce::ToggleButton exGlideToggle { "Glide (Siren)" };
    juce::ToggleButton exStaccatoToggle { "Staccato" };
    juce::TextButton exSaveBtn { "Save Exercise" };

    // --- Routines Tab ---
    RoutineListModel routineListModel { *this };
    juce::ListBox routineListBox { "EditRoutines", &routineListModel };
    juce::TextButton rNewBtn { "+ New" };
    juce::TextButton rDupBtn { "Duplicate" };
    juce::TextButton rDelBtn { "Delete" };

    Routine editingRoutine;
    int selectedRoutineStepRow = -1;
    juce::Label rNameLbl { {}, "Routine Name" };
    juce::TextEditor rNameEdit;
    juce::Label rDescLbl { {}, "Description" };
    juce::TextEditor rDescEdit;
    juce::Label rDurationLbl;

    RoutineStepsModel rStepsModel { *this };
    juce::ListBox rStepsList { "EditRoutineSteps", &rStepsModel };
    juce::ComboBox rAddExCombo;
    juce::TextButton rAddStepBtn { "+ Add Step" };
    juce::TextButton rMoveUpBtn { "Move Up" };
    juce::TextButton rMoveDownBtn { "Move Down" };
    juce::TextButton rRemoveStepBtn { "Remove" };
    juce::TextButton rSaveBtn { "Save Routine" };

    void setTab(Tab t);
    void loadExerciseIntoForm(const Exercise& ex);
    void saveExerciseFromForm();
    void loadRoutineIntoForm(const Routine& r);
    void saveRoutineFromForm();
    void updateRoutineDurationBadge();
    void setStatus(const juce::String& msg);
};

} // namespace vt
