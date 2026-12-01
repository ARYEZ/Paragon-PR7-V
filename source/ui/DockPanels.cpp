#include "DockPanels.h"

#include "Parameters.h"
#include "ui/Finish.h"
#include "ui/ParagonLookAndFeel.h"

namespace DockStyle
{
    void drawPanel (juce::Graphics& g, juce::Rectangle<float> area)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0e0b0f), 0.0f, area.getY(),
                                                 juce::Colour (0xff09070a), 0.0f, area.getBottom(), false));
        g.fillRoundedRectangle (area, 8.0f);
        g.setColour (ParagonColours::panelEdge);
        g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);
    }

    void drawTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
    {
        g.setColour (ParagonColours::text.withAlpha (0.9f));
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (title, area, juce::Justification::centredLeft, false);
    }
}

namespace
{
    void styleButton (juce::TextButton& button, bool primary)
    {
        button.setColour (juce::TextButton::buttonColourId, primary ? ParagonColours::accentDim.withAlpha (0.6f) : juce::Colour (0xff151217));
        button.setColour (juce::TextButton::textColourOffId, primary ? ParagonColours::accent : ParagonColours::text);
    }

    void styleCombo (juce::ComboBox& box)
    {
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff09070a));
        box.setColour (juce::ComboBox::outlineColourId, ParagonColours::panelEdge);
        box.setColour (juce::ComboBox::textColourId, ParagonColours::text);
        box.setColour (juce::ComboBox::arrowColourId, ParagonColours::text);
    }
}

//==============================================================================
SettingsPage::SettingsPage (ParagonX1AudioProcessor& p)
    : processor (p),
      muteAttachment (p.getParameters(), ParamIDs::tunerMute, muteWhileTuning)
{
    reference.setRange (430.0, 450.0, 1.0);
    reference.setTextValueSuffix (" Hz");
    reference.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    reference.setColour (juce::Slider::textBoxTextColourId, ParagonColours::accent);
    reference.setColour (juce::Slider::trackColourId, ParagonColours::accent);
    reference.setColour (juce::Slider::thumbColourId, ParagonColours::accent);
    reference.setDoubleClickReturnValue (true, 440.0);
    reference.onValueChange = [this] { processor.setTunerReferenceHz (reference.getValue()); };
    reference.setTooltip ("The pitch the tuner calls A4. 440 Hz is standard; some bands tune to 432 or 442. Double-click for 440.");

    muteWhileTuning.setColour (juce::ToggleButton::textColourId, ParagonColours::text);

    for (int cc = 1; cc <= 127; ++cc)
        ccBox.addItem ("CC " + juce::String (cc) + (cc == 11 ? "  (Expression, standard)" : cc == 7 ? "  (Volume)" : cc == 4 ? "  (Foot controller)" : ""), cc);
    styleCombo (ccBox);
    ccBox.onChange = [this] { processor.setExpressionCc (ccBox.getSelectedId()); };

    styleButton (openFolder, false);
    openFolder.onClick = [this]
    {
        processor.getRigLibrary().getFolder().createDirectory();
        processor.getRigLibrary().getFolder().startAsProcess();
    };

    obsidian.setTooltip ("OBSIDIAN: a pearl black unit, with black keys and knobs in neon pink-to-orange rings");
    aurora.setTooltip ("AURORA: a pearl white unit, with black keys and knobs in neon pink-to-orange rings");
    obsidian.onClick = [] { Finish::set (Finish::Type::obsidian); };
    aurora.onClick = [] { Finish::set (Finish::Type::aurora); };
    Finish::changes().addChangeListener (this);
    showFinish();

    checkUpdates.onClick = [this]
    {
        // Lit: the answer already in hand is shown again; otherwise GitHub is asked.
        if (updates->isUpdateReady())
            updates->handleAnswer (*updates->getAnswer(), false);
        else
            updates->check (false);
    };
    autoUpdates.setColour (juce::ToggleButton::textColourId, ParagonColours::text);
    autoUpdates.setTooltip ("When a PR7-V window opens, at most once a day, asks GitHub whether a newer version is out. "
                            "It only lights SETTINGS and this key; nothing is downloaded until you choose to.");
    autoUpdates.onClick = [this] { updates->setAutoCheck (autoUpdates.getToggleState()); };
    updatePanel.onShowChanged = [this] { showUpdates(); };
    updates->addChangeListener (this);

    for (auto* component : std::initializer_list<juce::Component*> { &reference, &muteWhileTuning, &ccBox, &openFolder, &obsidian, &aurora,
                                                                      &checkUpdates, &autoUpdates })
        addAndMakeVisible (component);
    addChildComponent (updatePanel);
    showUpdates();
    startTimer (5000);
}

SettingsPage::~SettingsPage()
{
    updates->removeChangeListener (this);
    Finish::changes().removeChangeListener (this);
}

void SettingsPage::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &Finish::changes())
        showFinish();
    else
        showUpdates();
}

void SettingsPage::timerCallback()
{
    stopTimer();
    updates->checkIfDue();
}

void SettingsPage::showUpdates()
{
    const auto lit = updates->isUpdateReady();
    checkUpdates.setButtonText (lit ? "UPDATE READY" : updates->isChecking() ? "CHECKING..." : "CHECK FOR UPDATES");
    styleButton (checkUpdates, lit);
    checkUpdates.setTooltip (lit ? updates->getAnswer()->newest + " is out: click to see what's new and update"
                                 : "Asks GitHub whether a newer Paragon PR7-V is out, and shows what's new in it");
    autoUpdates.setToggleState (updates->getAutoCheck(), juce::dontSendNotification);
    const auto show = updatePanel.wantsToShow();
    if (updatePanel.isVisible() != show)
    {
        updatePanel.setVisible (show);
        if (show)
            updatePanel.toFront (false);
    }
}

void SettingsPage::showFinish()
{
    // The chosen finish is lit like the dock's primary buttons.
    styleButton (obsidian, Finish::get() == Finish::Type::obsidian);
    styleButton (aurora, Finish::get() == Finish::Type::aurora);
    repaint();
}

void SettingsPage::visibilityChanged()
{
    // Settings can change from a loaded project, so read them each time the page opens.
    reference.setValue (processor.getTunerReferenceHz(), juce::dontSendNotification);
    ccBox.setSelectedId (processor.getExpressionCc(), juce::dontSendNotification);
}

void SettingsPage::paint (juce::Graphics& g)
{
    const auto section = [&g] (juce::Rectangle<int> area, const juce::String& title, const juce::String& body)
    {
        DockStyle::drawPanel (g, area.toFloat());
        auto inner = area.reduced (24, 18);
        g.setColour (ParagonColours::text);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (title, inner.removeFromTop (24), juce::Justification::centredLeft, false);
        g.setColour (ParagonColours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (body, inner.removeFromTop (60), juce::Justification::topLeft, 4, 1.0f);
    };

    section (tunerArea, "TUNER", "Hold TAP or press TUNER on the pedal to tune. Reference pitch for A4:");
    section (expressionArea, "EXPRESSION PEDAL",
             "A MIDI expression pedal moves the on-screen pedal. Pick the MIDI controller it sends "
             "(most send CC 11), and route the MIDI track to Paragon PR7-V in your DAW.");
    section (finishArea, "FINISH",
             "The unit's colour: OBSIDIAN (pearl black) or AURORA (pearl white), both with black keys and knobs in neon pink-to-orange rings. "
             "Saved on this computer, so every Paragon PR7-V you open uses it.");
    section (rigsArea, "RIGS", "Your rigs are files in this folder, so you can back them up or share them:\n"
                               + processor.getRigLibrary().getFolder().getFullPathName());
    section (aboutArea, "ABOUT",
             juce::String ("Paragon PR7-V v") + JucePlugin_VersionString
                 + ". Free and open source under the GNU AGPLv3.\n"
                   "Built with JUCE (AGPLv3) and the Inter typeface (SIL OFL).");
    // (CHECK FOR UPDATES and its toggle sit under this text.)
}

void SettingsPage::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (area.getHeight() / 2 - 6);
    area.removeFromTop (12);
    const auto third = (top.getWidth() - 24) / 3;
    tunerArea = top.removeFromLeft (third);
    expressionArea = top.withTrimmedLeft (12).removeFromLeft (third);
    finishArea = top.withTrimmedLeft (24 + third);
    rigsArea = area.removeFromLeft (area.getWidth() / 2 - 6);
    aboutArea = area.withTrimmedLeft (12);

    auto tunerControls = tunerArea.reduced (24, 18).withTrimmedTop (90);
    reference.setBounds (tunerControls.removeFromTop (32).withWidth (juce::jmin (420, tunerControls.getWidth())));
    tunerControls.removeFromTop (12);
    muteWhileTuning.setBounds (tunerControls.removeFromTop (26).withWidth (360));

    ccBox.setBounds (expressionArea.reduced (24, 18).withTrimmedTop (100).removeFromTop (30).withWidth (300));
    openFolder.setBounds (rigsArea.reduced (24, 18).withTrimmedTop (100).removeFromTop (32).withWidth (200));
    auto finishButtons = finishArea.reduced (24, 18).withTrimmedTop (100).removeFromTop (32);
    const auto buttonWidth = juce::jmin (150, (finishButtons.getWidth() - 12) / 2);
    obsidian.setBounds (finishButtons.removeFromLeft (buttonWidth));
    aurora.setBounds (finishButtons.withTrimmedLeft (12).removeFromLeft (buttonWidth));

    auto updateRow = aboutArea.reduced (24, 18).withTrimmedTop (100).removeFromTop (32);
    checkUpdates.setBounds (updateRow.removeFromLeft (190));
    updateRow.removeFromLeft (16);
    autoUpdates.setBounds (updateRow);
    updatePanel.setBounds (getLocalBounds());
}
