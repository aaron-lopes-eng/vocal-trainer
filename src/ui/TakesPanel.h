#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../model/PresetLibrary.h"
#include "../audio/BackingTrackPlayer.h"
#include "../audio/TakeRecorder.h"
#include <functional>

namespace vt
{

class TakesPanel final : public juce::Component
{
public:
    TakesPanel(PresetLibrary& lib, BackingTrackPlayer& takePlayer);

    void refreshLanguage();
    void refreshTakesList();
    void updatePlaybackState(const BackingTrackSnapshot& takeSnap);

    std::function<void(const std::vector<RecordedPitchPoint>& points, bool isGhost)> onTakePitchOverlayChanged;

    void resized() override;

private:
    struct TakeListModel final : public juce::ListBoxModel
    {
        TakesPanel& owner;
        explicit TakeListModel(TakesPanel& o) : owner(o) {}
        int getNumRows() override;
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    };

    PresetLibrary& library;
    BackingTrackPlayer& takePlayer;

    juce::String selectedTakeId;
    bool ghostEnabled = false;

    juce::Label takesHeader;
    TakeListModel takeListModel { *this };
    juce::ListBox takesList { "TakesList", &takeListModel };

    juce::TextButton playStopBtn;
    juce::ToggleButton ghostToggle;
    juce::TextButton openFolderBtn;
    juce::TextButton deleteBtn;

    juce::Label notesHeader;
    juce::TextEditor lessonNotesEdit;
};

} // namespace vt
