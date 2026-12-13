#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include "../audio/BackingTrackPlayer.h"
#include "../audio/YouTubeAudioImporter.h"
#include "../audio/TakeRecorder.h"
#include <functional>
#include <memory>

namespace vt
{

// Unified Studio panel combining Free Sing, Backing Tracks (Local + YouTube),
// Recorded Takes (with dry or synced-with-backing playback & ghost overlay), and Lesson Notes.
class SongPracticePanel final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                public juce::TextDragAndDropTarget
{
public:
    SongPracticePanel(PresetLibrary& lib,
                      BackingTrackPlayer& backingPlayer,
                      BackingTrackPlayer& takePlayer);
    ~SongPracticePanel() override;

    void refreshLanguage();
    void refreshSongList();
    void refreshTakesList();
    void updatePlaybackState(const BackingTrackSnapshot& songSnap,
                             const BackingTrackSnapshot& takeSnap);

    juce::String getActiveSongSourceUrl() const;
    juce::String getActiveSongFilePath() const;
    bool isWithBackingEnabled() const noexcept { return withBackingToggle.getToggleState(); }

    // Programmatic entrypoints (also called when files/URLs are dropped anywhere on main window)
    bool loadLocalAudioFile(const juce::File& file, const juce::String& customTitle = {}, const juce::String& sourceUrl = {});
    void importYouTubeUrl(const juce::String& url);
    void showTakesSubTab();

    std::function<void(int rootPitchClass, bool isMinor)> onScaleHighlightChanged;
    std::function<void()> onSongLoadedAndActivated;
    std::function<void(const std::vector<RecordedPitchPoint>& points, bool isGhost)> onTakePitchOverlayChanged;
    std::function<void(const TakeItem& take)> onTakeSelectedForPreview;
    std::function<void(const TakeItem& take, bool withBacking)> onPlayTakeRequested;
    std::function<void()> onStopTakeRequested;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray& files, int, int) override;

    // TextDragAndDropTarget
    bool isInterestedInTextDrag(const juce::String& text) override;
    void textDragEnter(const juce::String&, int, int) override;
    void textDragExit(const juce::String&) override;
    void textDropped(const juce::String& text, int, int) override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum class SubTab { Songs = 0, Takes = 1, Notes = 2 };

    struct SongListModel final : public juce::ListBoxModel
    {
        SongPracticePanel& owner;
        explicit SongListModel(SongPracticePanel& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    struct TakeListModel final : public juce::ListBoxModel
    {
        SongPracticePanel& owner;
        explicit TakeListModel(SongPracticePanel& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    PresetLibrary& library;
    BackingTrackPlayer& backingPlayer;
    BackingTrackPlayer& takePlayer;
    YouTubeAudioImporter ytImporter;
    std::unique_ptr<juce::FileChooser> fileChooser;

    SubTab activeSubTab = SubTab::Songs;
    juce::String activeSongId;
    juce::String selectedTakeId;
    bool ghostEnabled = false;
    bool dragHovering = false;
    bool updatingControls = false;

    // Top: File & YouTube Import
    juce::TextButton openFileBtn;
    juce::TextEditor ytUrlEdit;
    juce::TextButton ytImportBtn;
    juce::Label statusLabel;

    // Backing Track Sound Controls (grouped inside TRACK CONTROLS card)
    juce::Label trackControlsHeader;
    juce::Rectangle<float> trackControlsCardRect;
    juce::Label transposeLbl;
    juce::Slider transposeSlider;
    juce::Label speedLbl;
    juce::Slider speedSlider;
    juce::Label scaleLbl;
    juce::ComboBox scaleBox;

    // Sub-tabs: Songs | Takes | Notes
    juce::TextButton subSongsBtn;
    juce::TextButton subTakesBtn;
    juce::TextButton subNotesBtn;

    // Sub-tab 1: Saved Songs
    SongListModel songListModel { *this };
    juce::ListBox songList { "SavedSongs", &songListModel };
    juce::TextButton removeSongBtn;

    // Sub-tab 2: Recorded Takes
    TakeListModel takeListModel { *this };
    juce::ListBox takesList { "TakesList", &takeListModel };
    juce::TextButton playStopTakeBtn;
    juce::ToggleButton withBackingToggle;
    juce::ToggleButton ghostToggle;
    juce::TextButton openTakesFolderBtn;
    juce::TextButton deleteTakeBtn;

    // Sub-tab 3: Lesson Notes
    juce::Label notesHeader;
    juce::TextEditor lessonNotesEdit;

    void setSubTab(SubTab t);
    void setStatus(const juce::String& text, bool isError = false);
    void populateScaleBox();
    void loadSongItem(const SongItem& song);
    void persistActiveSongSettings();
};

} // namespace vt
