#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/Icons.h"
#include "ui/UpdatePanel.h"

// The panels along the bottom of the PROCESSOR page:
//
//   FACEPLATE (Faceplate.h) | (the selected block's knobs) | EXPRESSION ASSIGN
//
// their shared look, and the SETTINGS page.

// Dark rounded panel with a small grey title, shared by the dock panels.
namespace DockStyle
{
    void drawPanel (juce::Graphics&, juce::Rectangle<float> area);
    void drawTitle (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title);
}

//==============================================================================
// SETTINGS: tuner reference pitch and mute, the expression pedal's MIDI
// controller, the unit's finish, where rigs are kept, and what the plugin
// is built from, with CHECK FOR UPDATES (0.57.0) under ABOUT.
class SettingsPage final : public juce::Component,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    explicit SettingsPage (ParagonX1AudioProcessor&);
    ~SettingsPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    juce::TextButton& getCheckUpdatesKey() noexcept { return checkUpdates; }
    juce::ToggleButton& getAutoUpdatesToggle() noexcept { return autoUpdates; }
    UpdatePanel& getUpdatePanel() noexcept { return updatePanel; }

private:
    ParagonX1AudioProcessor& processor;
    juce::Slider reference { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ToggleButton muteWhileTuning { "Mute the output while the tuner is on" };
    juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment;
    juce::ComboBox ccBox;
    juce::TextButton openFolder { "OPEN RIGS FOLDER" };
    juce::TextButton obsidian { "OBSIDIAN" }, aurora { "AURORA" };
    juce::Rectangle<int> tunerArea, expressionArea, finishArea, rigsArea, aboutArea;

    // CHECK FOR UPDATES: lit as UPDATE READY when a newer version is out; the panel covers
    // the page while it has something to show. The quiet check starts 5 s after the window opens.
    juce::SharedResourcePointer<PluginUpdates> updates;
    juce::TextButton checkUpdates { "CHECK FOR UPDATES" };
    juce::ToggleButton autoUpdates { "Check once a day when the window opens" };
    UpdatePanel updatePanel;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showFinish();
    void showUpdates();
};
