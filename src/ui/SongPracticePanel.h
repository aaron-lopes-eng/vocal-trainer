#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include "../audio/BackingTrackPlayer.h"
#include "../audio/YouTubeAudioImporter.h"
#include <functional>
#include <memory>

namespace vt
{

class SongPracticePanel final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                public juce::TextDragAndDropTarget
{
public:
    SongPracticePanel(PresetLibrary& lib, BackingTrackPlayer& player);
    ~SongPracticePanel() override;

    void refreshLanguage();
    void refreshSongList();
    void updatePlaybackState(const BackingTrackSnapshot& snap);

    // Programmatic entrypoints (also called when files/URLs are dropped anywhere on main window)
    bool loadLocalAudioFile(const juce::File& file, const juce::String& customTitle = {}, const juce::String& sourceUrl = {});
    void importYouTubeUrl(const juce::String& url);

    std::function<void(int rootPitchClass, bool isMinor)> onScaleHighlightChanged;
    std::function<void()> onSongLoadedAndActivated;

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
    struct SongListModel final : public juce::ListBoxModel
    {
        SongPracticePanel& owner;
        explicit SongListModel(SongPracticePanel& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    PresetLibrary& library;
    BackingTrackPlayer& backingPlayer;
    YouTubeAudioImporter ytImporter;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::String activeSongId;
    bool dragHovering = false;
    bool updatingControls = false;
    double currentDurationSec = 0.0;
    double currentPosSec = 0.0;

    juce::TextButton openFileBtn;
    juce::TextEditor ytUrlEdit;
    juce::TextButton ytImportBtn;
    juce::Label statusLabel;

    juce::Slider seekSlider;
    juce::Label timeLabel;
    juce::TextButton playPauseBtn;
    juce::TextButton stopBtn;

    juce::TextButton setABtn;
    juce::TextButton setBBtn;
    juce::ToggleButton loopABToggle;

    juce::Label transposeLbl;
    juce::Slider transposeSlider;
    juce::Label speedLbl;
    juce::Slider speedSlider;
    juce::Label volLbl;
    juce::Slider volSlider;
    juce::Label scaleLbl;
    juce::ComboBox scaleBox;

    juce::Label savedHeader;
    SongListModel songListModel { *this };
    juce::ListBox songList { "SavedSongs", &songListModel };
    juce::TextButton removeSongBtn;

    void setStatus(const juce::String& text, bool isError = false);
    void populateScaleBox();
    void loadSongItem(const SongItem& song);
    void persistActiveSongSettings();
};

} // namespace vt
