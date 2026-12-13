#include "TakesPanel.h"
#include "Theme.h"
#include "../model/Localization.h"
#include <cmath>

namespace vt
{

TakesPanel::TakesPanel(PresetLibrary& lib, BackingTrackPlayer& player)
    : library(lib), takePlayer(player)
{
    takesHeader.setFont(theme::makeFont(10.5f, true));
    takesHeader.setColour(juce::Label::textColourId, theme::textSecondary);
    addAndMakeVisible(takesHeader);

    takesList.setRowHeight(40);
    takesList.setOutlineThickness(1);
    addAndMakeVisible(takesList);

    playStopBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    playStopBtn.onClick = [this]
    {
        const auto snap = takePlayer.getSnapshot();
        if (snap.playing)
        {
            takePlayer.stop();
            return;
        }
        if (const auto* t = library.findTake(selectedTakeId))
        {
            const juce::File wav(t->wavFilePath);
            if (takePlayer.loadFile(wav, t->name))
            {
                if (onTakePitchOverlayChanged)
                {
                    auto pts = TakeRecorder::loadPitchTrace(TakeRecorder::getPitchFileForWav(wav));
                    onTakePitchOverlayChanged(pts, false);
                }
                takePlayer.play();
            }
        }
    };
    addAndMakeVisible(playStopBtn);

    ghostToggle.onClick = [this]
    {
        ghostEnabled = ghostToggle.getToggleState();
        if (onTakePitchOverlayChanged)
        {
            if (ghostEnabled)
            {
                if (const auto* t = library.findTake(selectedTakeId))
                {
                    auto pts = TakeRecorder::loadPitchTrace(TakeRecorder::getPitchFileForWav(juce::File(t->wavFilePath)));
                    onTakePitchOverlayChanged(pts, true);
                }
            }
            else
            {
                onTakePitchOverlayChanged({}, true);
            }
        }
    };
    addAndMakeVisible(ghostToggle);

    openFolderBtn.onClick = []
    {
        auto dir = TakeRecorder::getTakesDirectory();
        if (!dir.exists())
            dir.createDirectory();
        dir.revealToUser();
    };
    addAndMakeVisible(openFolderBtn);

    deleteBtn.onClick = [this]
    {
        if (const auto* t = library.findTake(selectedTakeId))
        {
            const juce::File wav(t->wavFilePath);
            takePlayer.stop();
            wav.deleteFile();
            TakeRecorder::getPitchFileForWav(wav).deleteFile();
            library.deleteTake(selectedTakeId);
            library.saveDefault();
            selectedTakeId.clear();
            refreshTakesList();
        }
    };
    addAndMakeVisible(deleteBtn);

    notesHeader.setFont(theme::makeFont(10.5f, true));
    notesHeader.setColour(juce::Label::textColourId, theme::textSecondary);
    addAndMakeVisible(notesHeader);

    lessonNotesEdit.setMultiLine(true);
    lessonNotesEdit.setReturnKeyStartsNewLine(true);
    lessonNotesEdit.setScrollbarsShown(true);
    lessonNotesEdit.setText(library.getProfile().lessonNotes, juce::dontSendNotification);
    lessonNotesEdit.onTextChange = [this]
    {
        library.getProfile().lessonNotes = lessonNotesEdit.getText();
        library.saveDefault();
    };
    addAndMakeVisible(lessonNotesEdit);

    refreshLanguage();
    refreshTakesList();
}

void TakesPanel::refreshLanguage()
{
    takesHeader.setText(tr("takes.header"), juce::dontSendNotification);
    playStopBtn.setButtonText(takePlayer.getSnapshot().playing ? tr("takes.stop") : tr("takes.play"));
    ghostToggle.setButtonText(tr("takes.ghost"));
    openFolderBtn.setButtonText(tr("takes.openFolder"));
    deleteBtn.setButtonText(tr("takes.delete"));
    notesHeader.setText(tr("takes.notesHeader"), juce::dontSendNotification);
    lessonNotesEdit.setTextToShowWhenEmpty(tr("takes.notesPlaceholder"), theme::textMuted);
    takesList.repaint();
}

void TakesPanel::refreshTakesList()
{
    if (selectedTakeId.isEmpty() && !library.getTakes().empty())
        selectedTakeId = library.getTakes().front().id;
    takesList.updateContent();
    const bool hasSel = (library.findTake(selectedTakeId) != nullptr);
    playStopBtn.setEnabled(hasSel);
    ghostToggle.setEnabled(hasSel);
    deleteBtn.setEnabled(hasSel);
    takesList.repaint();
}

void TakesPanel::updatePlaybackState(const BackingTrackSnapshot& takeSnap)
{
    playStopBtn.setButtonText(takeSnap.playing ? tr("takes.stop") : tr("takes.play"));
    playStopBtn.setToggleState(takeSnap.playing, juce::dontSendNotification);
}

void TakesPanel::resized()
{
    auto area = getLocalBounds();

    takesHeader.setBounds(area.removeFromTop(18));
    const int listH = std::max(100, area.getHeight() - 210);
    takesList.setBounds(area.removeFromTop(listH));
    area.removeFromTop(6);

    auto row1 = area.removeFromTop(26);
    playStopBtn.setBounds(row1.removeFromLeft(row1.getWidth() / 2 - 2));
    row1.removeFromLeft(4);
    ghostToggle.setBounds(row1);
    area.removeFromTop(4);

    auto row2 = area.removeFromTop(24);
    openFolderBtn.setBounds(row2.removeFromLeft(row2.getWidth() - 72));
    row2.removeFromLeft(4);
    deleteBtn.setBounds(row2);
    area.removeFromTop(10);

    notesHeader.setBounds(area.removeFromTop(18));
    lessonNotesEdit.setBounds(area);
}

// ----- TakeListModel -----

int TakesPanel::TakeListModel::getNumRows()
{
    return static_cast<int>(owner.library.getTakes().size());
}

void TakesPanel::TakeListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& list = owner.library.getTakes();
    if (row < 0 || row >= static_cast<int>(list.size()))
        return;

    const auto& t = list[static_cast<size_t>(row)];
    const bool isCurrent = (t.id == owner.selectedTakeId) || selected;

    auto rect = juce::Rectangle<float>(2.0f, 1.5f, static_cast<float>(width - 4), static_cast<float>(height - 3));
    g.setColour(isCurrent ? theme::accentIndigo.withAlpha(0.30f) : theme::bgDeep.withAlpha(0.65f));
    g.fillRoundedRectangle(rect, 5.0f);
    if (isCurrent)
    {
        g.setColour(theme::accentCyan.withAlpha(0.75f));
        g.drawRoundedRectangle(rect, 5.0f, 1.0f);
    }

    auto inner = rect.toNearestInt().reduced(8, 3);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(11.5f, isCurrent));
    g.drawText(t.name, inner.removeFromTop(16), juce::Justification::centredLeft, true);

    const juce::String biasStr = (t.avgBiasCents >= 0.0 ? "+" : "") + juce::String(static_cast<int>(std::round(t.avgBiasCents))) + " ct";
    const juce::String meta = formatDuration(t.durationSeconds)
                              + u8("  ·  ") + juce::String(static_cast<int>(std::round(t.inTunePercent))) + "% " + tr("metrics.inTune")
                              + u8("  ·  ") + biasStr;
    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(9.8f));
    g.drawText(meta, inner, juce::Justification::centredLeft, true);
}

void TakesPanel::TakeListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& list = owner.library.getTakes();
    if (row >= 0 && row < static_cast<int>(list.size()))
    {
        owner.selectedTakeId = list[static_cast<size_t>(row)].id;
        owner.refreshTakesList();
    }
}

} // namespace vt
