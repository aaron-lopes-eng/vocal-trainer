#include "SongPracticePanel.h"
#include "Theme.h"
#include "../model/Localization.h"
#include <algorithm>
#include <cmath>

namespace vt
{

namespace
{
bool isSupportedAudioExt(const juce::String& path)
{
    const auto ext = juce::File(path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".aiff" || ext == ".aif";
}
} // namespace

SongPracticePanel::SongPracticePanel(PresetLibrary& lib,
                                     BackingTrackPlayer& player,
                                     BackingTrackPlayer& takePl)
    : library(lib), backingPlayer(player), takePlayer(takePl)
{
    openFileBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            tr("song.openFile"),
            juce::File::getSpecialLocation(juce::File::userMusicDirectory),
            BackingTrackPlayer::getSupportedWildcard());
        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc)
                                 {
                                     const auto f = fc.getResult();
                                     if (f.existsAsFile())
                                         loadLocalAudioFile(f);
                                 });
    };
    addAndMakeVisible(openFileBtn);

    ytUrlEdit.setMultiLine(false);
    ytUrlEdit.onReturnKey = [this]
    {
        if (ytUrlEdit.getText().trim().isNotEmpty())
            importYouTubeUrl(ytUrlEdit.getText());
    };
    addAndMakeVisible(ytUrlEdit);

    ytImportBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    ytImportBtn.onClick = [this] { importYouTubeUrl(ytUrlEdit.getText()); };
    addAndMakeVisible(ytImportBtn);

    statusLabel.setFont(theme::makeFont(10.5f));
    statusLabel.setColour(juce::Label::textColourId, theme::textSecondary);
    addAndMakeVisible(statusLabel);

    auto styleLbl = [&](juce::Label& l)
    {
        l.setFont(theme::makeFont(10.5f, true));
        l.setColour(juce::Label::textColourId, theme::textSecondary);
        addAndMakeVisible(l);
    };

    styleLbl(trackControlsHeader);
    trackControlsHeader.setFont(theme::makeFont(9.8f, true));

    styleLbl(transposeLbl);
    transposeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    transposeSlider.setRange(-6.0, 6.0, 1.0);
    transposeSlider.setValue(0.0, juce::dontSendNotification);
    transposeSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
    transposeSlider.setTextValueSuffix(" st");
    transposeSlider.onValueChange = [this]
    {
        if (updatingControls) return;
        backingPlayer.setTransposeSemitones(static_cast<float>(transposeSlider.getValue()));
        persistActiveSongSettings();
    };
    addAndMakeVisible(transposeSlider);

    styleLbl(speedLbl);
    speedSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    speedSlider.setRange(0.70, 1.25, 0.05);
    speedSlider.setValue(1.0, juce::dontSendNotification);
    speedSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
    speedSlider.setTextValueSuffix("x");
    speedSlider.onValueChange = [this]
    {
        if (updatingControls) return;
        backingPlayer.setSpeedRatio(speedSlider.getValue());
        persistActiveSongSettings();
    };
    addAndMakeVisible(speedSlider);

    styleLbl(scaleLbl);
    scaleBox.onChange = [this]
    {
        if (updatingControls) return;
        const int sel = scaleBox.getSelectedId();
        int rootPc = -1;
        bool minor = false;
        if (sel >= 2)
        {
            const int idx = sel - 2;
            rootPc = idx / 2;
            minor = (idx % 2) == 1;
        }
        if (onScaleHighlightChanged)
            onScaleHighlightChanged(rootPc, minor);
        persistActiveSongSettings();
    };
    addAndMakeVisible(scaleBox);

    // Sub-tabs
    subSongsBtn.onClick = [this] { setSubTab(SubTab::Songs); };
    subTakesBtn.onClick = [this] { setSubTab(SubTab::Takes); };
    subNotesBtn.onClick = [this] { setSubTab(SubTab::Notes); };
    addAndMakeVisible(subSongsBtn);
    addAndMakeVisible(subTakesBtn);
    addAndMakeVisible(subNotesBtn);

    // Sub-tab 1: Saved Songs
    songList.setRowHeight(36);
    songList.setOutlineThickness(1);
    addAndMakeVisible(songList);

    removeSongBtn.onClick = [this]
    {
        if (activeSongId.isNotEmpty() && library.deleteSong(activeSongId))
        {
            library.saveDefault();
            activeSongId.clear();
            refreshSongList();
        }
    };
    addAndMakeVisible(removeSongBtn);

    // Sub-tab 2: Recorded Takes
    takesList.setRowHeight(40);
    takesList.setOutlineThickness(1);
    addAndMakeVisible(takesList);

    playStopTakeBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    playStopTakeBtn.onClick = [this]
    {
        if (takePlayer.getSnapshot().playing)
        {
            if (onStopTakeRequested)
                onStopTakeRequested();
            return;
        }
        if (const auto* t = library.findTake(selectedTakeId))
        {
            if (onPlayTakeRequested)
                onPlayTakeRequested(*t, withBackingToggle.getToggleState());
        }
    };
    addAndMakeVisible(playStopTakeBtn);

    withBackingToggle.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(withBackingToggle);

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

    openTakesFolderBtn.onClick = []
    {
        auto dir = TakeRecorder::getTakesDirectory();
        if (!dir.exists())
            dir.createDirectory();
        dir.revealToUser();
    };
    addAndMakeVisible(openTakesFolderBtn);

    deleteTakeBtn.onClick = [this]
    {
        if (const auto* t = library.findTake(selectedTakeId))
        {
            if (onStopTakeRequested)
                onStopTakeRequested();
            const juce::File wav(t->wavFilePath);
            wav.deleteFile();
            TakeRecorder::getPitchFileForWav(wav).deleteFile();
            library.deleteTake(selectedTakeId);
            library.saveDefault();
            selectedTakeId.clear();
            refreshTakesList();
        }
    };
    addAndMakeVisible(deleteTakeBtn);

    // Sub-tab 3: Lesson Notes
    styleLbl(notesHeader);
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
    setSubTab(SubTab::Songs);
    refreshSongList();
    refreshTakesList();
}

SongPracticePanel::~SongPracticePanel()
{
    ytImporter.cancelPending();
}

void SongPracticePanel::showTakesSubTab()
{
    setSubTab(SubTab::Takes);
}

void SongPracticePanel::setSubTab(SubTab t)
{
    activeSubTab = t;
    subSongsBtn.setToggleState(t == SubTab::Songs, juce::dontSendNotification);
    subTakesBtn.setToggleState(t == SubTab::Takes, juce::dontSendNotification);
    subNotesBtn.setToggleState(t == SubTab::Notes, juce::dontSendNotification);

    const bool sVis = (t == SubTab::Songs);
    const bool tVis = (t == SubTab::Takes);
    const bool nVis = (t == SubTab::Notes);

    songList.setVisible(sVis);
    removeSongBtn.setVisible(sVis);

    takesList.setVisible(tVis);
    playStopTakeBtn.setVisible(tVis);
    withBackingToggle.setVisible(tVis);
    ghostToggle.setVisible(tVis);
    openTakesFolderBtn.setVisible(tVis);
    deleteTakeBtn.setVisible(tVis);

    notesHeader.setVisible(nVis);
    lessonNotesEdit.setVisible(nVis);

    resized();
    repaint();
}

juce::String SongPracticePanel::getActiveSongSourceUrl() const
{
    if (const auto* s = library.findSong(activeSongId))
        return s->sourceUrl;
    return {};
}

juce::String SongPracticePanel::getActiveSongFilePath() const
{
    if (const auto* s = library.findSong(activeSongId))
        return s->filePath;
    return {};
}

void SongPracticePanel::setStatus(const juce::String& text, bool isError)
{
    statusLabel.setColour(juce::Label::textColourId, isError ? theme::pitchOff : theme::accentCyan);
    statusLabel.setText(text, juce::dontSendNotification);
}

void SongPracticePanel::populateScaleBox()
{
    static constexpr const char* kPitchNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int prevSel = std::max(1, scaleBox.getSelectedId());
    updatingControls = true;
    scaleBox.clear(juce::dontSendNotification);
    scaleBox.addItem(tr("song.scaleOff"), 1);
    int id = 2;
    for (int pc = 0; pc < 12; ++pc)
    {
        scaleBox.addItem(juce::String(kPitchNames[pc]) + " " + tr("song.major"), id++);
        scaleBox.addItem(juce::String(kPitchNames[pc]) + " " + tr("song.minor"), id++);
    }
    scaleBox.setSelectedId(prevSel, juce::dontSendNotification);
    updatingControls = false;
}

void SongPracticePanel::refreshLanguage()
{
    openFileBtn.setButtonText(tr("song.openFile"));
    ytUrlEdit.setTextToShowWhenEmpty(tr("song.ytPlaceholder"), theme::textMuted);
    ytImportBtn.setButtonText(tr("song.ytImport"));
    trackControlsHeader.setText(tr("studio.trackControls"), juce::dontSendNotification);
    transposeLbl.setText(tr("song.transpose"), juce::dontSendNotification);
    speedLbl.setText(tr("song.speed"), juce::dontSendNotification);
    scaleLbl.setText(tr("song.scaleKey"), juce::dontSendNotification);

    subSongsBtn.setButtonText(tr("tab.songs"));
    subTakesBtn.setButtonText(tr("tab.takes"));
    subNotesBtn.setButtonText(tr("tab.notes"));
    removeSongBtn.setButtonText(tr("song.remove"));

    playStopTakeBtn.setButtonText(takePlayer.getSnapshot().playing ? tr("takes.stop") : tr("takes.play"));
    withBackingToggle.setButtonText(tr("takes.withBacking"));
    ghostToggle.setButtonText(tr("takes.ghost"));
    openTakesFolderBtn.setButtonText(tr("takes.openFolder"));
    deleteTakeBtn.setButtonText(tr("takes.delete"));
    notesHeader.setText(tr("takes.notesHeader"), juce::dontSendNotification);
    lessonNotesEdit.setTextToShowWhenEmpty(tr("takes.notesPlaceholder"), theme::textMuted);

    populateScaleBox();
    if (statusLabel.getText().isEmpty())
        setStatus(tr("song.dropHint"), false);
    repaint();
}

void SongPracticePanel::refreshSongList()
{
    songList.updateContent();
    removeSongBtn.setEnabled(activeSongId.isNotEmpty());
    songList.repaint();
}

void SongPracticePanel::refreshTakesList()
{
    if (selectedTakeId.isEmpty() && !library.getTakes().empty())
        selectedTakeId = library.getTakes().front().id;
    takesList.updateContent();
    const auto* selTake = library.findTake(selectedTakeId);
    const bool hasSel = (selTake != nullptr);
    playStopTakeBtn.setEnabled(hasSel);
    withBackingToggle.setEnabled(hasSel && selTake->backingFilePath.isNotEmpty());
    ghostToggle.setEnabled(hasSel);
    deleteTakeBtn.setEnabled(hasSel);
    takesList.repaint();
}

bool SongPracticePanel::loadLocalAudioFile(const juce::File& file,
                                           const juce::String& customTitle,
                                           const juce::String& sourceUrl)
{
    juce::String err;
    if (!backingPlayer.loadFile(file, customTitle, &err))
    {
        setStatus(err, true);
        return false;
    }

    SongItem item;
    item.id = PresetLibrary::generateUniqueId("song");
    item.title = customTitle.isNotEmpty() ? customTitle : file.getFileNameWithoutExtension();
    item.filePath = file.getFullPathName();
    item.sourceUrl = sourceUrl;

    for (const auto& existing : library.getSongs())
    {
        if (existing.filePath == item.filePath)
        {
            item = existing;
            if (customTitle.isNotEmpty())
                item.title = customTitle;
            break;
        }
    }

    library.upsertSong(item);
    library.saveDefault();
    activeSongId = item.id;

    updatingControls = true;
    transposeSlider.setValue(item.preferredTranspose, juce::dontSendNotification);
    speedSlider.setValue(item.preferredSpeed, juce::dontSendNotification);
    backingPlayer.setTransposeSemitones(item.preferredTranspose);
    backingPlayer.setSpeedRatio(item.preferredSpeed);
    const int scaleId = (item.scaleRootPitchClass >= 0) ? (2 + item.scaleRootPitchClass * 2 + (item.scaleIsMinor ? 1 : 0)) : 1;
    scaleBox.setSelectedId(scaleId, juce::dontSendNotification);
    updatingControls = false;

    if (onScaleHighlightChanged)
        onScaleHighlightChanged(item.scaleRootPitchClass, item.scaleIsMinor);

    setStatus(item.title, false);
    refreshSongList();

    if (onSongLoadedAndActivated)
        onSongLoadedAndActivated();

    return true;
}

void SongPracticePanel::loadSongItem(const SongItem& song)
{
    if (song.sourceUrl.isNotEmpty()
        && (song.title.startsWithIgnoreCase("WARNING:") || song.title.startsWithIgnoreCase("ERROR:")))
    {
        importYouTubeUrl(song.sourceUrl);
        return;
    }

    const juce::File f(song.filePath);
    if (!f.existsAsFile())
    {
        if (song.sourceUrl.isNotEmpty())
        {
            importYouTubeUrl(song.sourceUrl);
            return;
        }
        setStatus("File missing: " + song.title, true);
        return;
    }

    loadLocalAudioFile(f, song.title, song.sourceUrl);
}

void SongPracticePanel::persistActiveSongSettings()
{
    if (activeSongId.isEmpty())
        return;

    if (const auto* existing = library.findSong(activeSongId))
    {
        SongItem updated = *existing;
        updated.preferredTranspose = static_cast<float>(transposeSlider.getValue());
        updated.preferredSpeed = speedSlider.getValue();

        const int sel = scaleBox.getSelectedId();
        if (sel >= 2)
        {
            const int idx = sel - 2;
            updated.scaleRootPitchClass = idx / 2;
            updated.scaleIsMinor = (idx % 2) == 1;
        }
        else
        {
            updated.scaleRootPitchClass = -1;
            updated.scaleIsMinor = false;
        }

        library.upsertSong(updated);
        library.saveDefault();
    }
}

void SongPracticePanel::importYouTubeUrl(const juce::String& url)
{
    const auto trimmed = url.trim();
    if (!YouTubeAudioImporter::isValidYouTubeUrl(trimmed))
    {
        setStatus(tr("yt.invalidUrl"), true);
        return;
    }

    ytImportBtn.setEnabled(false);
    setStatus(tr("yt.fetchingInfo"), false);

    juce::Component::SafePointer<SongPracticePanel> safeThis(this);
    ytImporter.importUrlAsync(
        trimmed,
        [safeThis](const juce::String& statusMsg)
        {
            juce::MessageManager::callAsync([safeThis, statusMsg]
            {
                if (safeThis != nullptr)
                    safeThis->setStatus(statusMsg, false);
            });
        },
        [safeThis](const YouTubeImportResult& result)
        {
            juce::MessageManager::callAsync([safeThis, result]
            {
                if (safeThis == nullptr)
                    return;
                safeThis->ytImportBtn.setEnabled(true);
                if (result.success)
                {
                    safeThis->ytUrlEdit.clear();
                    safeThis->loadLocalAudioFile(result.audioFile, result.title, result.sourceUrl);
                }
                else
                {
                    safeThis->setStatus(result.errorMessage, true);
                }
            });
        });
}

void SongPracticePanel::updatePlaybackState(const BackingTrackSnapshot& /*songSnap*/,
                                            const BackingTrackSnapshot& takeSnap)
{
    playStopTakeBtn.setButtonText(takeSnap.playing ? tr("takes.stop") : tr("takes.play"));
    playStopTakeBtn.setToggleState(takeSnap.playing, juce::dontSendNotification);
}

// ----- Drag & Drop -----

bool SongPracticePanel::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isSupportedAudioExt(f))
            return true;
    return false;
}

void SongPracticePanel::fileDragEnter(const juce::StringArray&, int, int) { dragHovering = true; repaint(); }
void SongPracticePanel::fileDragExit(const juce::StringArray&) { dragHovering = false; repaint(); }

void SongPracticePanel::filesDropped(const juce::StringArray& files, int, int)
{
    dragHovering = false;
    repaint();
    for (const auto& f : files)
    {
        if (isSupportedAudioExt(f))
        {
            loadLocalAudioFile(juce::File(f));
            break;
        }
    }
}

bool SongPracticePanel::isInterestedInTextDrag(const juce::String& text)
{
    return YouTubeAudioImporter::isValidYouTubeUrl(text);
}

void SongPracticePanel::textDragEnter(const juce::String&, int, int) { dragHovering = true; repaint(); }
void SongPracticePanel::textDragExit(const juce::String&) { dragHovering = false; repaint(); }

void SongPracticePanel::textDropped(const juce::String& text, int, int)
{
    dragHovering = false;
    repaint();
    if (YouTubeAudioImporter::isValidYouTubeUrl(text))
    {
        ytUrlEdit.setText(text.trim());
        importYouTubeUrl(text);
    }
}

void SongPracticePanel::paint(juce::Graphics& g)
{
    if (!trackControlsCardRect.isEmpty())
    {
        g.setColour(theme::bgDeep.withAlpha(0.75f));
        g.fillRoundedRectangle(trackControlsCardRect, 7.0f);
        g.setColour(theme::borderSubtle);
        g.drawRoundedRectangle(trackControlsCardRect, 7.0f, 1.0f);
    }

    if (dragHovering)
    {
        g.setColour(theme::accentCyan.withAlpha(0.14f));
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 8.0f);
        g.setColour(theme::accentCyan);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 8.0f, 2.0f);
    }
}

void SongPracticePanel::resized()
{
    auto area = getLocalBounds();

    // Backing Track / YouTube import controls
    openFileBtn.setBounds(area.removeFromTop(26));
    area.removeFromTop(5);

    auto ytRow = area.removeFromTop(26);
    ytImportBtn.setBounds(ytRow.removeFromRight(76));
    ytRow.removeFromRight(4);
    ytUrlEdit.setBounds(ytRow);
    area.removeFromTop(4);

    statusLabel.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);

    // Bordered TRACK CONTROLS card (Key Transpose, Speed, Scale Grid)
    auto cardArea = area.removeFromTop(104);
    trackControlsCardRect = cardArea.toFloat();
    auto cardInner = cardArea.reduced(8, 6);

    trackControlsHeader.setBounds(cardInner.removeFromTop(15));
    cardInner.removeFromTop(4);

    auto rowT = cardInner.removeFromTop(22);
    transposeLbl.setBounds(rowT.removeFromLeft(58));
    transposeSlider.setBounds(rowT);
    cardInner.removeFromTop(4);

    auto rowS = cardInner.removeFromTop(22);
    speedLbl.setBounds(rowS.removeFromLeft(58));
    speedSlider.setBounds(rowS);
    cardInner.removeFromTop(4);

    auto rowK = cardInner.removeFromTop(23);
    scaleLbl.setBounds(rowK.removeFromLeft(58));
    scaleBox.setBounds(rowK);

    area.removeFromTop(10);

    // Sub-tab selector (Songs | Takes | Notes)
    auto subRow = area.removeFromTop(26);
    const int sw = subRow.getWidth() / 3;
    subSongsBtn.setBounds(subRow.removeFromLeft(sw).reduced(1, 0));
    subTakesBtn.setBounds(subRow.removeFromLeft(sw).reduced(1, 0));
    subNotesBtn.setBounds(subRow.reduced(1, 0));
    area.removeFromTop(8);

    if (activeSubTab == SubTab::Songs)
    {
        removeSongBtn.setBounds(area.removeFromBottom(26));
        area.removeFromBottom(6);
        songList.setBounds(area);
    }
    else if (activeSubTab == SubTab::Takes)
    {
        auto bot2 = area.removeFromBottom(26);
        area.removeFromBottom(4);
        auto bot1 = area.removeFromBottom(26);
        area.removeFromBottom(4);
        auto bot0 = area.removeFromBottom(24);
        area.removeFromBottom(6);
        takesList.setBounds(area);

        withBackingToggle.setBounds(bot0.removeFromLeft(bot0.getWidth() / 2));
        ghostToggle.setBounds(bot0);

        playStopTakeBtn.setBounds(bot1);

        deleteTakeBtn.setBounds(bot2.removeFromRight(68));
        bot2.removeFromRight(4);
        openTakesFolderBtn.setBounds(bot2);
    }
    else
    {
        notesHeader.setBounds(area.removeFromTop(18));
        lessonNotesEdit.setBounds(area);
    }
}

// ----- SongListModel -----

int SongPracticePanel::SongListModel::getNumRows()
{
    return static_cast<int>(owner.library.getSongs().size());
}

void SongPracticePanel::SongListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& list = owner.library.getSongs();
    if (row < 0 || row >= static_cast<int>(list.size()))
        return;

    const auto& s = list[static_cast<size_t>(row)];
    const bool isCurrent = (s.id == owner.activeSongId) || selected;

    auto rect = juce::Rectangle<float>(2.0f, 1.5f, static_cast<float>(width - 4), static_cast<float>(height - 3));
    g.setColour(isCurrent ? theme::accentIndigo.withAlpha(0.30f) : theme::bgDeep.withAlpha(0.65f));
    g.fillRoundedRectangle(rect, 5.0f);
    if (isCurrent)
    {
        g.setColour(theme::accentCyan.withAlpha(0.75f));
        g.drawRoundedRectangle(rect, 5.0f, 1.0f);
    }

    auto inner = rect.toNearestInt().reduced(8, 2);
    g.setColour(theme::textPrimary);
    g.setFont(theme::makeFont(11.5f, isCurrent));
    g.drawText(s.title, inner.removeFromTop(16), juce::Justification::centredLeft, true);

    juce::String badge = s.sourceUrl.isNotEmpty() ? "YouTube" : "Local";
    if (std::abs(s.preferredTranspose) >= 0.5f)
        badge += u8("  ·  ") + juce::String(s.preferredTranspose > 0 ? "+" : "") + juce::String(static_cast<int>(s.preferredTranspose)) + " st";
    if (std::abs(s.preferredSpeed - 1.0) >= 0.02)
        badge += u8("  ·  ") + juce::String(s.preferredSpeed, 2) + "x";

    g.setColour(theme::textMuted);
    g.setFont(theme::makeFont(9.5f));
    g.drawText(badge, inner, juce::Justification::centredLeft, true);
}

void SongPracticePanel::SongListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& list = owner.library.getSongs();
    if (row >= 0 && row < static_cast<int>(list.size()))
        owner.loadSongItem(list[static_cast<size_t>(row)]);
}

// ----- TakeListModel -----

int SongPracticePanel::TakeListModel::getNumRows()
{
    return static_cast<int>(owner.library.getTakes().size());
}

void SongPracticePanel::TakeListModel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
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
    juce::String meta = formatDuration(t.durationSeconds)
                        + u8("  ·  ") + juce::String(static_cast<int>(std::round(t.inTunePercent))) + "% " + tr("metrics.inTune")
                        + u8("  ·  ") + biasStr;
    if (t.backingFilePath.isNotEmpty())
        meta += u8("  ·  ") + tr("song.dryWavHint");

    g.setColour(theme::textSecondary);
    g.setFont(theme::makeFont(9.5f));
    g.drawText(meta, inner, juce::Justification::centredLeft, true);
}

void SongPracticePanel::TakeListModel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    const auto& list = owner.library.getTakes();
    if (row >= 0 && row < static_cast<int>(list.size()))
    {
        const auto& take = list[static_cast<size_t>(row)];
        owner.selectedTakeId = take.id;
        owner.refreshTakesList();
        if (owner.onTakeSelectedForPreview)
            owner.onTakeSelectedForPreview(take);
    }
}

} // namespace vt
