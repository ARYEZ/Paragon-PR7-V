#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginUpdates.h"

// CHECK FOR UPDATES (0.57.0): the SETTINGS page's view of PluginUpdates, in the
// page's look (a dock panel, its title and body fonts, the dock's keys). It covers
// the page while there is something to show: CHECKING..., UP TO DATE, "x.y.z IS
// READY" with every newer version's notes and UPDATE / DOWNLOAD ONLY / LATER, the
// download's progress bar and CANCEL, "THE UPDATE INSTALLS WHEN YOU CLOSE <DAW>",
// the folder to copy from by hand, or "UPDATED TO x.y.z" once after an update.
// It only shows; PluginUpdates does the work.
class UpdatePanel final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    UpdatePanel();
    ~UpdatePanel() override;

    // Shown while PluginUpdates has something to show (anything but idle).
    bool wantsToShow() const;
    std::function<void()> onShowChanged;   // (the page shows or hides it)

    juce::String getTitle() const;
    juce::String getMessage() const;
    juce::String getNotes() const { return notes.getText(); }
    juce::TextButton& getUpdateKey() noexcept { return updateNow; }
    juce::TextButton& getDownloadKey() noexcept { return downloadOnly; }
    juce::TextButton& getLaterKey() noexcept { return later; }
    juce::TextButton& getCheckAgainKey() noexcept { return checkAgain; }
    juce::TextButton& getCancelKey() noexcept { return cancel; }
    juce::TextButton& getOpenFolderKey() noexcept { return openFolder; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::SharedResourcePointer<PluginUpdates> updates;
    juce::TextEditor notes;
    juce::TextButton updateNow { "UPDATE" }, downloadOnly { "DOWNLOAD ONLY" }, later { "LATER" },
                     checkAgain { "CHECK AGAIN" }, cancel { "CANCEL" }, openFolder { "OPEN FOLDER" };
    juce::Rectangle<int> titleArea, messageArea, progressArea;
    double shownProgress = -2.0;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
};
