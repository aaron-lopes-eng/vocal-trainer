#include "ExerciseEditorComponent.h"
#include "Theme.h"
#include "../model/Localization.h"
#include <algorithm>

namespace vt
{

ExerciseEditorComponent::ExerciseEditorComponent(PresetLibrary& lib)
    : library(lib)
{
    setOpaque(true);

    tabExercisesBtn.onClick = [this] { setTab(Tab::Exercises); };
    tabRoutinesBtn.onClick  = [this] { setTab(Tab::Routines); };
    closeBtn.onClick        = [this] { if (onCloseRequested) onCloseRequested(); };

    addAndMakeVisible(tabExercisesBtn);
    addAndMakeVisible(tabRoutinesBtn);
    addAndMakeVisible(closeBtn);

    statusLabel.setFont(theme::makeFont(12.0f, true));
    statusLabel.setColour(juce::Label::textColourId, theme::pitchGood);
    statusLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(statusLabel);

    auto styleLabel = [](juce::Label& l)
    {
        l.setFont(theme::makeFont(11.0f, true));
        l.setColour(juce::Label::textColourId, theme::textSecondary);
    };

    // --- Exercises tab setup ---
    exListBox.setRowHeight(36);
    exListBox.setOutlineThickness(1);
    addAndMakeVisible(exListBox);

    exNewBtn.onClick = [this]
    {
        Exercise ex;
        ex.id = PresetLibrary::generateUniqueId("ex_custom");
        ex.name = tr("ed.newExDefaultName");
        ex.syllableCue = "La / Ah";
        ex.techniqueTip = tr("ed.newExDefaultTip");
        ex.notes = { {0, 0.5}, {2, 0.5}, {4, 0.5}, {5, 0.5}, {7, 0.5}, {5, 0.5}, {4, 0.5}, {2, 0.5}, {0, 1.0} };
        ex.defaultBpm = 100.0;
        ex.isBuiltIn = false;
        library.upsertExercise(ex);
        library.saveDefault();
        loadExerciseIntoForm(ex);
        refresh();
        if (onLibraryChanged) onLibraryChanged();
        setStatus(tr("ed.statusCreatedEx"));
    };

    exDupBtn.onClick = [this]
    {
        Exercise copy = editingExercise;
        copy.id = PresetLibrary::generateUniqueId("ex_custom");
        copy.name = editingExercise.name + tr("ed.copySuffix");
        copy.isBuiltIn = false;
        library.upsertExercise(copy);
        library.saveDefault();
        loadExerciseIntoForm(copy);
        refresh();
        if (onLibraryChanged) onLibraryChanged();
        setStatus(tr("ed.statusDupEx"));
    };

    exDelBtn.onClick = [this]
    {
        if (library.deleteExercise(editingExercise.id))
        {
            library.saveDefault();
            if (!library.getExercises().empty())
                loadExerciseIntoForm(library.getExercises().front());
            refresh();
            if (onLibraryChanged) onLibraryChanged();
            setStatus(tr("ed.statusDelEx"));
        }
    };

    addAndMakeVisible(exNewBtn);
    addAndMakeVisible(exDupBtn);
    addAndMakeVisible(exDelBtn);

    styleLabel(exNameLbl);    addAndMakeVisible(exNameLbl);    addAndMakeVisible(exNameEdit);
    styleLabel(exCueLbl);     addAndMakeVisible(exCueLbl);     addAndMakeVisible(exCueEdit);
    styleLabel(exTipLbl);     addAndMakeVisible(exTipLbl);     addAndMakeVisible(exTipEdit);
    styleLabel(exPatternLbl); addAndMakeVisible(exPatternLbl); addAndMakeVisible(exPatternEdit);

    auto setupPreset = [&](juce::TextButton& btn, const juce::String& pat, double dur, bool glide)
    {
        btn.onClick = [this, pat, dur, glide]
        {
            exPatternEdit.setText(pat);
            exNoteDurSlider.setValue(dur, juce::dontSendNotification);
            exGlideToggle.setToggleState(glide, juce::dontSendNotification);
        };
        addAndMakeVisible(btn);
    };
    setupPreset(preset5ToneBtn,    "0, 2, 4, 5, 7, 5, 4, 2, 0",         0.5, false);
    setupPreset(presetOctArpBtn,   "0, 4, 7, 12, 7, 4, 0",               0.5, false);
    setupPreset(presetBridgeArpBtn,"0, 4, 7, 12, 16, 12, 7, 4, 0",       0.5, false);
    setupPreset(presetDesc5Btn,    "7, 5, 4, 2, 0",                      0.5, false);
    setupPreset(presetSirenBtn,    "0, 12, 0",                           1.5, true);
    setupPreset(presetHoldBtn,     "0",                                  4.0, false);

    styleLabel(exBpmLbl);
    exBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    exBpmSlider.setRange(45.0, 200.0, 1.0);
    exBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    addAndMakeVisible(exBpmLbl);
    addAndMakeVisible(exBpmSlider);

    styleLabel(exNoteDurLbl);
    exNoteDurSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    exNoteDurSlider.setRange(0.25, 4.0, 0.125);
    exNoteDurSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    addAndMakeVisible(exNoteDurLbl);
    addAndMakeVisible(exNoteDurSlider);

    styleLabel(exProgLbl);
    exProgBox.addItem("Up & Down", 1);
    exProgBox.addItem("Ascending Only", 2);
    exProgBox.addItem("Descending Only", 3);
    exProgBox.addItem("Single Key", 4);
    addAndMakeVisible(exProgLbl);
    addAndMakeVisible(exProgBox);

    styleLabel(exTrimLbl);
    exTrimLowSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    exTrimLowSlider.setRange(0.0, 12.0, 1.0);
    exTrimLowSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 36, 22);
    exTrimHighSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    exTrimHighSlider.setRange(0.0, 12.0, 1.0);
    exTrimHighSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 36, 22);
    addAndMakeVisible(exTrimLbl);
    addAndMakeVisible(exTrimLowSlider);
    addAndMakeVisible(exTrimHighSlider);

    addAndMakeVisible(exChordCueToggle);
    addAndMakeVisible(exGlideToggle);
    addAndMakeVisible(exStaccatoToggle);

    exSaveBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    exSaveBtn.onClick = [this] { saveExerciseFromForm(); };
    addAndMakeVisible(exSaveBtn);

    // --- Routines tab setup ---
    routineListBox.setRowHeight(36);
    routineListBox.setOutlineThickness(1);
    addAndMakeVisible(routineListBox);

    rNewBtn.onClick = [this]
    {
        Routine r;
        r.id = PresetLibrary::generateUniqueId("routine_custom");
        r.name = tr("ed.newRoutineDefault");
        r.description = tr("ed.newRoutineDesc");
        r.isBuiltIn = false;
        if (!library.getExercises().empty())
            r.steps.push_back({ library.getExercises().front().id, 0.0, -1, -1 });
        library.upsertRoutine(r);
        library.saveDefault();
        loadRoutineIntoForm(r);
        refresh();
        if (onLibraryChanged) onLibraryChanged();
        setStatus(tr("ed.statusCreatedR"));
    };

    rDupBtn.onClick = [this]
    {
        Routine copy = editingRoutine;
        copy.id = PresetLibrary::generateUniqueId("routine_custom");
        copy.name = editingRoutine.name + tr("ed.copySuffix");
        copy.isBuiltIn = false;
        library.upsertRoutine(copy);
        library.saveDefault();
        loadRoutineIntoForm(copy);
        refresh();
        if (onLibraryChanged) onLibraryChanged();
        setStatus(tr("ed.statusDupR"));
    };

    rDelBtn.onClick = [this]
    {
        if (library.deleteRoutine(editingRoutine.id))
        {
            library.saveDefault();
            if (!library.getRoutines().empty())
                loadRoutineIntoForm(library.getRoutines().front());
            refresh();
            if (onLibraryChanged) onLibraryChanged();
            setStatus(tr("ed.statusDelR"));
        }
    };

    addAndMakeVisible(rNewBtn);
    addAndMakeVisible(rDupBtn);
    addAndMakeVisible(rDelBtn);

    styleLabel(rNameLbl); addAndMakeVisible(rNameLbl); addAndMakeVisible(rNameEdit);
    styleLabel(rDescLbl); addAndMakeVisible(rDescLbl); addAndMakeVisible(rDescEdit);

    rDurationLbl.setFont(theme::makeFont(12.5f, true));
    rDurationLbl.setColour(juce::Label::textColourId, theme::accentCyan);
    addAndMakeVisible(rDurationLbl);

    rStepsList.setRowHeight(32);
    rStepsList.setOutlineThickness(1);
    addAndMakeVisible(rStepsList);

    rAddStepBtn.onClick = [this]
    {
        const int idx = rAddExCombo.getSelectedId() - 1;
        const auto& allEx = library.getExercises();
        if (idx >= 0 && idx < static_cast<int>(allEx.size()))
        {
            editingRoutine.steps.push_back({ allEx[static_cast<size_t>(idx)].id, 0.0, -1, -1 });
            selectedRoutineStepRow = static_cast<int>(editingRoutine.steps.size()) - 1;
            rStepsList.updateContent();
            rStepsList.selectRow(selectedRoutineStepRow);
            updateRoutineDurationBadge();
        }
    };

    rMoveUpBtn.onClick = [this]
    {
        if (selectedRoutineStepRow > 0 && selectedRoutineStepRow < static_cast<int>(editingRoutine.steps.size()))
        {
            std::swap(editingRoutine.steps[static_cast<size_t>(selectedRoutineStepRow)],
                      editingRoutine.steps[static_cast<size_t>(selectedRoutineStepRow - 1)]);
            --selectedRoutineStepRow;
            rStepsList.updateContent();
            rStepsList.selectRow(selectedRoutineStepRow);
        }
    };

    rMoveDownBtn.onClick = [this]
    {
        if (selectedRoutineStepRow >= 0 && selectedRoutineStepRow + 1 < static_cast<int>(editingRoutine.steps.size()))
        {
            std::swap(editingRoutine.steps[static_cast<size_t>(selectedRoutineStepRow)],
                      editingRoutine.steps[static_cast<size_t>(selectedRoutineStepRow + 1)]);
            ++selectedRoutineStepRow;
            rStepsList.updateContent();
            rStepsList.selectRow(selectedRoutineStepRow);
        }
    };

    rRemoveStepBtn.onClick = [this]
    {
        if (selectedRoutineStepRow >= 0 && selectedRoutineStepRow < static_cast<int>(editingRoutine.steps.size()))
        {
            editingRoutine.steps.erase(editingRoutine.steps.begin() + selectedRoutineStepRow);
            selectedRoutineStepRow = std::min(selectedRoutineStepRow, static_cast<int>(editingRoutine.steps.size()) - 1);
            rStepsList.updateContent();
            if (selectedRoutineStepRow >= 0)
                rStepsList.selectRow(selectedRoutineStepRow);
            updateRoutineDurationBadge();
        }
    };

    rSaveBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    rSaveBtn.onClick = [this] { saveRoutineFromForm(); };

    addAndMakeVisible(rAddExCombo);
    addAndMakeVisible(rAddStepBtn);
    addAndMakeVisible(rMoveUpBtn);
    addAndMakeVisible(rMoveDownBtn);
    addAndMakeVisible(rRemoveStepBtn);
    addAndMakeVisible(rSaveBtn);

    if (!library.getExercises().empty())
        loadExerciseIntoForm(library.getExercises().front());
    if (!library.getRoutines().empty())
        loadRoutineIntoForm(library.getRoutines().front());

    refreshLanguage();
    setTab(Tab::Exercises);
    refresh();
}

void ExerciseEditorComponent::refreshLanguage()
{
    tabExercisesBtn.setButtonText(tr("ed.tabExercises"));
    tabRoutinesBtn.setButtonText(tr("ed.tabRoutines"));
    closeBtn.setButtonText(tr("ed.done"));

    exNewBtn.setButtonText(tr("ed.new"));
    exDupBtn.setButtonText(tr("ed.duplicate"));
    exDelBtn.setButtonText(tr("ed.delete"));
    exNameLbl.setText(tr("ed.exName"), juce::dontSendNotification);
    exCueLbl.setText(tr("ed.exCue"), juce::dontSendNotification);
    exTipLbl.setText(tr("ed.exTip"), juce::dontSendNotification);
    exPatternLbl.setText(tr("ed.exPattern"), juce::dontSendNotification);
    preset5ToneBtn.setButtonText(tr("ed.preset5Tone"));
    presetOctArpBtn.setButtonText(tr("ed.presetOctArp"));
    presetBridgeArpBtn.setButtonText(tr("ed.preset10thArp"));
    presetDesc5Btn.setButtonText(tr("ed.presetDesc5"));
    presetSirenBtn.setButtonText(tr("ed.presetSiren"));
    presetHoldBtn.setButtonText(tr("ed.presetHold"));
    exBpmLbl.setText(tr("ed.defaultBpm"), juce::dontSendNotification);
    exNoteDurLbl.setText(tr("ed.noteBeats"), juce::dontSendNotification);
    exProgLbl.setText(tr("ed.progression"), juce::dontSendNotification);

    const int prevProg = std::max(1, exProgBox.getSelectedId());
    exProgBox.clear(juce::dontSendNotification);
    exProgBox.addItem(tr("ed.progUpDown"), 1);
    exProgBox.addItem(tr("ed.progAsc"), 2);
    exProgBox.addItem(tr("ed.progDesc"), 3);
    exProgBox.addItem(tr("ed.progSingle"), 4);
    exProgBox.setSelectedId(prevProg, juce::dontSendNotification);

    exTrimLbl.setText(tr("ed.rangeTrim"), juce::dontSendNotification);
    exChordCueToggle.setButtonText(tr("ed.chordCue"));
    exGlideToggle.setButtonText(tr("ed.glide"));
    exStaccatoToggle.setButtonText(tr("ed.staccato"));
    exSaveBtn.setButtonText(tr("ed.saveExercise"));

    rNewBtn.setButtonText(tr("ed.new"));
    rDupBtn.setButtonText(tr("ed.duplicate"));
    rDelBtn.setButtonText(tr("ed.delete"));
    rNameLbl.setText(tr("ed.rName"), juce::dontSendNotification);
    rDescLbl.setText(tr("ed.rDesc"), juce::dontSendNotification);
    rAddStepBtn.setButtonText(tr("ed.addStep"));
    rMoveUpBtn.setButtonText(tr("ed.moveUp"));
    rMoveDownBtn.setButtonText(tr("ed.moveDown"));
    rRemoveStepBtn.setButtonText(tr("ed.remove"));
    rSaveBtn.setButtonText(tr("ed.saveRoutine"));

    if (const auto* ex = library.findExercise(editingExercise.id))
        loadExerciseIntoForm(*ex);
    if (const auto* r = library.findRoutine(editingRoutine.id))
        loadRoutineIntoForm(*r);

    refresh();
}

void ExerciseEditorComponent::setStatus(const juce::String& msg)
{
    statusLabel.setText(msg, juce::dontSendNotification);
}

void ExerciseEditorComponent::refresh()
{
    exListBox.updateContent();
    routineListBox.updateContent();
    rStepsList.updateContent();

    rAddExCombo.clear(juce::dontSendNotification);
    const auto& allEx = library.getExercises();
    for (size_t i = 0; i < allEx.size(); ++i)
        rAddExCombo.addItem(allEx[i].name + " (" + allEx[i].syllableCue + ")", static_cast<int>(i) + 1);
    if (!allEx.empty())
        rAddExCombo.setSelectedId(1, juce::dontSendNotification);

    updateRoutineDurationBadge();
}

void ExerciseEditorComponent::setTab(Tab t)
{
    activeTab = t;
    tabExercisesBtn.setToggleState(t == Tab::Exercises, juce::dontSendNotification);
    tabRoutinesBtn.setToggleState(t == Tab::Routines, juce::dontSendNotification);

    const bool exVis = (t == Tab::Exercises);
    const bool rVis = (t == Tab::Routines);

    for (auto* c : std::initializer_list<juce::Component*>{
             &exListBox, &exNewBtn, &exDupBtn, &exDelBtn,
             &exNameLbl, &exNameEdit, &exCueLbl, &exCueEdit, &exTipLbl, &exTipEdit,
             &exPatternLbl, &exPatternEdit,
             &preset5ToneBtn, &presetOctArpBtn, &presetBridgeArpBtn, &presetDesc5Btn, &presetSirenBtn, &presetHoldBtn,
             &exBpmLbl, &exBpmSlider, &exNoteDurLbl, &exNoteDurSlider,
             &exProgLbl, &exProgBox, &exTrimLbl, &exTrimLowSlider, &exTrimHighSlider,
             &exChordCueToggle, &exGlideToggle, &exStaccatoToggle, &exSaveBtn })
    {
        c->setVisible(exVis);
    }

    for (auto* c : std::initializer_list<juce::Component*>{
             &routineListBox, &rNewBtn, &rDupBtn, &rDelBtn,
             &rNameLbl, &rNameEdit, &rDescLbl, &rDescEdit, &rDurationLbl,
             &rStepsList, &rAddExCombo, &rAddStepBtn, &rMoveUpBtn, &rMoveDownBtn, &rRemoveStepBtn, &rSaveBtn })
    {
        c->setVisible(rVis);
    }

    resized();
    repaint();
}

void ExerciseEditorComponent::loadExerciseIntoForm(const Exercise& ex)
{
    editingExercise = ex;
    exNameEdit.setText(ex.name);
    exCueEdit.setText(ex.syllableCue);
    exTipEdit.setText(ex.techniqueTip);

    juce::StringArray tokens;
    for (const auto& n : ex.notes)
        tokens.add(n.isRest() ? "R" : juce::String(n.semitoneOffset));
    exPatternEdit.setText(tokens.joinIntoString(", "));

    exBpmSlider.setValue(ex.defaultBpm, juce::dontSendNotification);
    const double baseDur = ex.notes.empty() ? 0.5 : ex.notes.front().durationBeats;
    exNoteDurSlider.setValue(baseDur, juce::dontSendNotification);
    exProgBox.setSelectedId(static_cast<int>(ex.progression) + 1, juce::dontSendNotification);
    exTrimLowSlider.setValue(ex.rangeTrimLow, juce::dontSendNotification);
    exTrimHighSlider.setValue(ex.rangeTrimHigh, juce::dontSendNotification);
    exChordCueToggle.setToggleState(ex.playChordCue, juce::dontSendNotification);
    exGlideToggle.setToggleState(!ex.notes.empty() && ex.notes.front().isGlide, juce::dontSendNotification);
    exStaccatoToggle.setToggleState(!ex.notes.empty() && ex.notes.front().isStaccato, juce::dontSendNotification);

    exDelBtn.setEnabled(!ex.isBuiltIn);
}

void ExerciseEditorComponent::saveExerciseFromForm()
{
    if (editingExercise.id.isEmpty())
        editingExercise.id = PresetLibrary::generateUniqueId("ex_custom");

    editingExercise.name = exNameEdit.getText().trim();
    if (editingExercise.name.isEmpty())
        editingExercise.name = "Untitled Exercise";

    editingExercise.syllableCue = exCueEdit.getText().trim();
    editingExercise.techniqueTip = exTipEdit.getText().trim();
    editingExercise.defaultBpm = exBpmSlider.getValue();
    editingExercise.progression = static_cast<ProgressionMode>(std::max(0, exProgBox.getSelectedId() - 1));
    editingExercise.rangeTrimLow = static_cast<int>(exTrimLowSlider.getValue());
    editingExercise.rangeTrimHigh = static_cast<int>(exTrimHighSlider.getValue());
    editingExercise.playChordCue = exChordCueToggle.getToggleState();

    const double baseDur = exNoteDurSlider.getValue();
    const bool glide = exGlideToggle.getToggleState();
    const bool staccato = exStaccatoToggle.getToggleState();

    juce::StringArray tokens;
    tokens.addTokens(exPatternEdit.getText(), ",; ", "");
    tokens.removeEmptyStrings(true);

    std::vector<NoteStep> parsedNotes;
    for (int i = 0; i < tokens.size(); ++i)
    {
        NoteStep s;
        const auto tok = tokens[i].trim().toUpperCase();
        if (tok == "R" || tok == "-")
            s.semitoneOffset = -999;
        else
            s.semitoneOffset = std::clamp(tok.getIntValue(), -24, 36);

        const bool isLast = (i + 1 == tokens.size());
        s.durationBeats = (isLast && tokens.size() > 1) ? std::max(baseDur, 1.0) : baseDur;
        s.isGlide = glide;
        s.isStaccato = staccato && !isLast;
        parsedNotes.push_back(s);
    }

    if (parsedNotes.empty())
        parsedNotes.push_back({ 0, 1.0, false, false });

    editingExercise.notes = std::move(parsedNotes);
    library.upsertExercise(editingExercise);
    library.saveDefault();
    refresh();
    if (onLibraryChanged) onLibraryChanged();
    setStatus(tr("ed.statusSavedEx"));
}

void ExerciseEditorComponent::loadRoutineIntoForm(const Routine& r)
{
    editingRoutine = r;
    selectedRoutineStepRow = r.steps.empty() ? -1 : 0;
    rNameEdit.setText(r.name);
    rDescEdit.setText(r.description);
    rDelBtn.setEnabled(!r.isBuiltIn);
    rStepsList.updateContent();
    if (selectedRoutineStepRow >= 0)
        rStepsList.selectRow(selectedRoutineStepRow);
    updateRoutineDurationBadge();
}

void ExerciseEditorComponent::saveRoutineFromForm()
{
    if (editingRoutine.id.isEmpty())
        editingRoutine.id = PresetLibrary::generateUniqueId("routine_custom");

    editingRoutine.name = rNameEdit.getText().trim();
    if (editingRoutine.name.isEmpty())
        editingRoutine.name = "Custom Routine";
    editingRoutine.description = rDescEdit.getText().trim();

    library.upsertRoutine(editingRoutine);
    library.saveDefault();
    refresh();
    if (onLibraryChanged) onLibraryChanged();
    setStatus(tr("ed.statusSavedR"));
}

void ExerciseEditorComponent::updateRoutineDurationBadge()
{
    const double dur = estimateRoutineDurationSeconds(editingRoutine, library.getExercises(), library.getProfile());
    rDurationLbl.setText(tr("ed.estRuntime") + formatDuration(dur) + "  ("
                             + juce::String(editingRoutine.steps.size()) + " " + tr("meta.exercises") + ")",
                         juce::dontSendNotification);
}

void ExerciseEditorComponent::paint(juce::Graphics& g)
{
    g.fillAll(theme::bgDeep);
}

void ExerciseEditorComponent::resized()
{
    auto area = getLocalBounds().reduced(16);

    // Header
    auto header = area.removeFromTop(34);
    tabExercisesBtn.setBounds(header.removeFromLeft(120));
    header.removeFromLeft(6);
    tabRoutinesBtn.setBounds(header.removeFromLeft(120));
    closeBtn.setBounds(header.removeFromRight(106));
    header.removeFromRight(12);
    statusLabel.setBounds(header);

    area.removeFromTop(12);

    auto leftCol = area.removeFromLeft(280);
    area.removeFromLeft(16);
    auto rightCol = area;

    if (activeTab == Tab::Exercises)
    {
        auto leftBtns = leftCol.removeFromBottom(30);
        leftCol.removeFromBottom(8);
        exListBox.setBounds(leftCol);

        const int bw = leftBtns.getWidth() / 3;
        exNewBtn.setBounds(leftBtns.removeFromLeft(bw).reduced(2, 0));
        exDupBtn.setBounds(leftBtns.removeFromLeft(bw).reduced(2, 0));
        exDelBtn.setBounds(leftBtns.reduced(2, 0));

        // Right form
        auto row1 = rightCol.removeFromTop(52);
        auto nameHalf = row1.removeFromLeft(row1.getWidth() / 2 - 6);
        row1.removeFromLeft(12);
        exNameLbl.setBounds(nameHalf.removeFromTop(18));
        exNameEdit.setBounds(nameHalf);
        exCueLbl.setBounds(row1.removeFromTop(18));
        exCueEdit.setBounds(row1);

        rightCol.removeFromTop(10);
        exTipLbl.setBounds(rightCol.removeFromTop(18));
        exTipEdit.setBounds(rightCol.removeFromTop(30));

        rightCol.removeFromTop(10);
        exPatternLbl.setBounds(rightCol.removeFromTop(18));
        exPatternEdit.setBounds(rightCol.removeFromTop(30));

        rightCol.removeFromTop(6);
        auto presetRow = rightCol.removeFromTop(26);
        const int pw = std::min(100, presetRow.getWidth() / 6);
        preset5ToneBtn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));
        presetOctArpBtn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));
        presetBridgeArpBtn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));
        presetDesc5Btn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));
        presetSirenBtn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));
        presetHoldBtn.setBounds(presetRow.removeFromLeft(pw).reduced(2, 0));

        rightCol.removeFromTop(12);
        auto rowSliders = rightCol.removeFromTop(52);
        auto bpmHalf = rowSliders.removeFromLeft(rowSliders.getWidth() / 2 - 6);
        rowSliders.removeFromLeft(12);
        exBpmLbl.setBounds(bpmHalf.removeFromTop(18));
        exBpmSlider.setBounds(bpmHalf);
        exNoteDurLbl.setBounds(rowSliders.removeFromTop(18));
        exNoteDurSlider.setBounds(rowSliders);

        rightCol.removeFromTop(10);
        auto rowProg = rightCol.removeFromTop(52);
        auto progHalf = rowProg.removeFromLeft(200);
        rowProg.removeFromLeft(16);
        exProgLbl.setBounds(progHalf.removeFromTop(18));
        exProgBox.setBounds(progHalf.removeFromTop(30));
        exTrimLbl.setBounds(rowProg.removeFromTop(18));
        auto trimLowHalf = rowProg.removeFromLeft(rowProg.getWidth() / 2 - 4);
        rowProg.removeFromLeft(8);
        exTrimLowSlider.setBounds(trimLowHalf);
        exTrimHighSlider.setBounds(rowProg);

        rightCol.removeFromTop(12);
        auto toggleRow = rightCol.removeFromTop(28);
        exChordCueToggle.setBounds(toggleRow.removeFromLeft(180));
        exGlideToggle.setBounds(toggleRow.removeFromLeft(130));
        exStaccatoToggle.setBounds(toggleRow.removeFromLeft(110));

        rightCol.removeFromTop(16);
        exSaveBtn.setBounds(rightCol.removeFromTop(34).removeFromLeft(160));
    }
    else
    {
        auto leftBtns = leftCol.removeFromBottom(30);
        leftCol.removeFromBottom(8);
        routineListBox.setBounds(leftCol);

        const int bw = leftBtns.getWidth() / 3;
        rNewBtn.setBounds(leftBtns.removeFromLeft(bw).reduced(2, 0));
        rDupBtn.setBounds(leftBtns.removeFromLeft(bw).reduced(2, 0));
        rDelBtn.setBounds(leftBtns.reduced(2, 0));

        rNameLbl.setBounds(rightCol.removeFromTop(18));
        rNameEdit.setBounds(rightCol.removeFromTop(30));
        rightCol.removeFromTop(8);
        rDescLbl.setBounds(rightCol.removeFromTop(18));
        rDescEdit.setBounds(rightCol.removeFromTop(30));
        rightCol.removeFromTop(8);
        rDurationLbl.setBounds(rightCol.removeFromTop(22));
        rightCol.removeFromTop(8);

        auto bottomSave = rightCol.removeFromBottom(34);
        rightCol.removeFromBottom(10);
        auto addRow = rightCol.removeFromBottom(30);
        rightCol.removeFromBottom(8);

        rSaveBtn.setBounds(bottomSave.removeFromLeft(160));

        rAddStepBtn.setBounds(addRow.removeFromRight(100));
        addRow.removeFromRight(6);
        rAddExCombo.setBounds(addRow);

        auto stepControls = rightCol.removeFromRight(100);
        rightCol.removeFromRight(8);
        rStepsList.setBounds(rightCol);

        rMoveUpBtn.setBounds(stepControls.removeFromTop(30));
        stepControls.removeFromTop(6);
        rMoveDownBtn.setBounds(stepControls.removeFromTop(30));
        stepControls.removeFromTop(6);
        rRemoveStepBtn.setBounds(stepControls.removeFromTop(30));
    }
}

// ----- Models -----

int ExerciseEditorComponent::ExListModel::getNumRows()
{
    return static_cast<int>(owner.library.getExercises().size());
}

void ExerciseEditorComponent::ExListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& list = owner.library.getExercises();
    if (row < 0 || row >= static_cast<int>(list.size())) return;
    const auto& ex = list[static_cast<size_t>(row)];
    const bool active = (ex.id == owner.editingExercise.id) || selected;

    g.fillAll(active ? theme::accentIndigo.withAlpha(0.32f) : theme::bgPanel);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(12.0f, active));
    g.drawText(ex.name, 8, 2, width - 16, height - 4, juce::Justification::centredLeft, true);
}

void ExerciseEditorComponent::ExListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& list = owner.library.getExercises();
    if (row >= 0 && row < static_cast<int>(list.size()))
    {
        owner.loadExerciseIntoForm(list[static_cast<size_t>(row)]);
        owner.exListBox.repaint();
    }
}

int ExerciseEditorComponent::RoutineListModel::getNumRows()
{
    return static_cast<int>(owner.library.getRoutines().size());
}

void ExerciseEditorComponent::RoutineListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& list = owner.library.getRoutines();
    if (row < 0 || row >= static_cast<int>(list.size())) return;
    const auto& r = list[static_cast<size_t>(row)];
    const bool active = (r.id == owner.editingRoutine.id) || selected;

    g.fillAll(active ? theme::accentIndigo.withAlpha(0.32f) : theme::bgPanel);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(12.0f, active));
    g.drawText(r.name, 8, 2, width - 16, height - 4, juce::Justification::centredLeft, true);
}

void ExerciseEditorComponent::RoutineListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& list = owner.library.getRoutines();
    if (row >= 0 && row < static_cast<int>(list.size()))
    {
        owner.loadRoutineIntoForm(list[static_cast<size_t>(row)]);
        owner.routineListBox.repaint();
    }
}

int ExerciseEditorComponent::RoutineStepsModel::getNumRows()
{
    return static_cast<int>(owner.editingRoutine.steps.size());
}

void ExerciseEditorComponent::RoutineStepsModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int>(owner.editingRoutine.steps.size())) return;
    const auto& step = owner.editingRoutine.steps[static_cast<size_t>(row)];
    const auto* ex = owner.library.findExercise(step.exerciseId);

    g.fillAll(selected ? theme::accentCyan.withAlpha(0.24f) : theme::bgPanel);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(12.0f, selected));
    const juce::String text = juce::String(row + 1) + ". " + (ex != nullptr ? ex->name + " (" + ex->syllableCue + ")" : step.exerciseId);
    g.drawText(text, 8, 2, width - 16, height - 4, juce::Justification::centredLeft, true);
}

void ExerciseEditorComponent::RoutineStepsModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    owner.selectedRoutineStepRow = row;
    owner.rStepsList.repaint();
}

} // namespace vt
