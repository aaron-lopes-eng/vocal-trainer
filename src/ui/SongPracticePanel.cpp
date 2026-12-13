#include "SongPracticePanel.h"
#include "Theme.h"
#include "../model/Localization.h"
#include <algorithm>

namespace vt
{

namespace
{
juce::String formatMmSs(double sec)
{
    const int s = std::max(0, static_cast<int>(std::floor(sec)));
    const int m = s / 60;
    const int r = s % 60;
    return juce::String(m).paddedLeft('0', 2) + ":" + juce::String(r).paddedLeft('0', 2);
}

bool isSupportedAudioExt(const juce::String& path)
{
    const auto ext = juce::File(path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".aiff" || ext == ".aif";
}
} // namespace

SongPracticePanel::SongPracticePanel(PresetLibrary& lib, BackingTrackPlayer& player)
    : library(lib), backingPlayer(player)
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
    ytImportBtn.onClick = [this]
    {
        importYouTubeUrl(ytUrlEdit.getText());
    };
    addAndMakeVisible(ytImportBtn);

    statusLabel.setFont(theme::makeFont(10.5f));
    statusLabel.setColour(juce::Label::textColourId, theme::textSecondary);
    addAndMakeVisible(statusLabel);

    seekSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    seekSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    seekSlider.setRange(0.0, 1.0, 0.01);
    seekSlider.onDragEnd = [this]
    {
        backingPlayer.setPositionSeconds(seekSlider.getValue());
    };
    seekSlider.onValueChange = [this]
    {
        if (!updatingControls && seekSlider.isMouseButtonDown())
            backingPlayer.setPositionSeconds(seekSlider.getValue());
    };
    addAndMakeVisible(seekSlider);

    timeLabel.setFont(theme::makeFont(10.5f, true));
    timeLabel.setColour(juce::Label::textColourId, theme::accentCyan);
    timeLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(timeLabel);

    playPauseBtn.setColour(juce::TextButton::buttonColourId, theme::accentIndigo);
    playPauseBtn.onClick = [this] { backingPlayer.togglePlayPause(); };
    stopBtn.onClick      = [this] { backingPlayer.stop(); };
    addAndMakeVisible(playPauseBtn);
    addAndMakeVisible(stopBtn);

    setABtn.onClick = [this] { backingPlayer.setLoopA(currentPosSec); };
    setBBtn.onClick = [this]
    {
        backingPlayer.setLoopB(currentPosSec);
        backingPlayer.setLoopEnabled(true);
        loopABToggle.setToggleState(true, juce::dontSendNotification);
    };
    loopABToggle.onClick = [this]
    {
        backingPlayer.setLoopEnabled(loopABToggle.getToggleState());
    };
    addAndMakeVisible(setABtn);
    addAndMakeVisible(setBBtn);
    addAndMakeVisible(loopABToggle);

    auto styleLbl = [&](juce::Label& l)
    {
        l.setFont(theme::makeFont(10.5f, true));
        l.setColour(juce::Label::textColourId, theme::textSecondary);
        addAndMakeVisible(l);
    };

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

    styleLbl(volLbl);
    volSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    volSlider.setRange(0.0, 1.0, 0.01);
    volSlider.setValue(library.getProfile().backingVolume, juce::dontSendNotification);
    volSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    volSlider.onValueChange = [this]
    {
        if (updatingControls) return;
        const float v = static_cast<float>(volSlider.getValue());
        backingPlayer.setVolume(v);
        library.getProfile().backingVolume = v;
        library.saveDefault();
    };
    addAndMakeVisible(volSlider);

    styleLbl(scaleLbl);
    scaleBox.onChange = [this]
    {
        if (updatingControls) return;
        const int sel = scaleBox.getSelectedId();
        int rootPc = -1;
        bool minor = false;
        if (sel >= 2)
        {
            const int idx = sel - 2; // 0..23
            rootPc = idx / 2;
            minor = (idx % 2) == 1;
        }
        if (onScaleHighlightChanged)
            onScaleHighlightChanged(rootPc, minor);
        persistActiveSongSettings();
    };
    addAndMakeVisible(scaleBox);

    styleLbl(savedHeader);
    songList.setRowHeight(34);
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

    refreshLanguage();
    refreshSongList();
}

SongPracticePanel::~SongPracticePanel()
{
    ytImporter.cancelPending();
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
    stopBtn.setButtonText(tr("song.stop"));
    setABtn.setButtonText(tr("song.setA"));
    setBBtn.setButtonText(tr("song.setB"));
    loopABToggle.setButtonText(tr("song.loopAB"));
    transposeLbl.setText(tr("song.transpose"), juce::dontSendNotification);
    speedLbl.setText(tr("song.speed"), juce::dontSendNotification);
    volLbl.setText(tr("song.volume"), juce::dontSendNotification);
    scaleLbl.setText(tr("song.scaleKey"), juce::dontSendNotification);
    savedHeader.setText(tr("song.savedList"), juce::dontSendNotification);
    removeSongBtn.setButtonText(tr("song.remove"));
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

    // Preserve existing settings if already in library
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

void SongPracticePanel::updatePlaybackState(const BackingTrackSnapshot& snap)
{
    currentDurationSec = snap.durationSeconds;
    currentPosSec = snap.positionSeconds;

    playPauseBtn.setEnabled(snap.loaded);
    stopBtn.setEnabled(snap.loaded);
    setABtn.setEnabled(snap.loaded);
    setBBtn.setEnabled(snap.loaded);
    loopABToggle.setEnabled(snap.loaded);
    seekSlider.setEnabled(snap.loaded);

    playPauseBtn.setButtonText(snap.playing ? tr("song.pause") : tr("song.play"));
    playPauseBtn.setToggleState(snap.playing, juce::dontSendNotification);

    updatingControls = true;
    if (snap.loaded && snap.durationSeconds > 0.1)
    {
        if (!seekSlider.isMouseButtonDown())
        {
            seekSlider.setRange(0.0, snap.durationSeconds, 0.05);
            seekSlider.setValue(snap.positionSeconds, juce::dontSendNotification);
        }
        juce::String t = formatMmSs(snap.positionSeconds) + " / " + formatMmSs(snap.durationSeconds);
        if (snap.loopEnabled)
            t += "  [A-B]";
        timeLabel.setText(t, juce::dontSendNotification);
    }
    else
    {
        timeLabel.setText("00:00 / 00:00", juce::dontSendNotification);
    }
    loopABToggle.setToggleState(snap.loopEnabled, juce::dontSendNotification);
    updatingControls = false;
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

    openFileBtn.setBounds(area.removeFromTop(28));
    area.removeFromTop(6);

    auto ytRow = area.removeFromTop(26);
    ytImportBtn.setBounds(ytRow.removeFromRight(76));
    ytRow.removeFromRight(4);
    ytUrlEdit.setBounds(ytRow);
    area.removeFromTop(4);

    statusLabel.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);

    // Seek + time
    auto seekRow = area.removeFromTop(22);
    timeLabel.setBounds(seekRow.removeFromRight(106));
    seekSlider.setBounds(seekRow);
    area.removeFromTop(4);

    // Play / Stop
    auto playRow = area.removeFromTop(26);
    stopBtn.setBounds(playRow.removeFromRight(62));
    playRow.removeFromRight(4);
    playPauseBtn.setBounds(playRow);
    area.removeFromTop(6);

    // Loop A/B
    auto loopRow = area.removeFromTop(24);
    setABtn.setBounds(loopRow.removeFromLeft(66));
    loopRow.removeFromLeft(4);
    setBBtn.setBounds(loopRow.removeFromLeft(66));
    loopRow.removeFromLeft(4);
    loopABToggle.setBounds(loopRow);
    area.removeFromTop(6);

    // Transpose / Speed / Volume / Scale
    auto rowT = area.removeFromTop(22);
    transposeLbl.setBounds(rowT.removeFromLeft(64));
    transposeSlider.setBounds(rowT);
    area.removeFromTop(4);

    auto rowS = area.removeFromTop(22);
    speedLbl.setBounds(rowS.removeFromLeft(64));
    speedSlider.setBounds(rowS);
    area.removeFromTop(4);

    auto rowV = area.removeFromTop(22);
    volLbl.setBounds(rowV.removeFromLeft(64));
    volSlider.setBounds(rowV);
    area.removeFromTop(6);

    auto rowK = area.removeFromTop(24);
    scaleLbl.setBounds(rowK.removeFromLeft(64));
    scaleBox.setBounds(rowK);
    area.removeFromTop(8);

    auto hdrRow = area.removeFromTop(20);
    removeSongBtn.setBounds(hdrRow.removeFromRight(66));
    savedHeader.setBounds(hdrRow);
    area.removeFromTop(4);

    songList.setBounds(area);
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

} // namespace vt
