#include "UpdatePanel.h"

#include "ui/DockPanels.h"
#include "ui/ParagonLookAndFeel.h"

namespace
{
    // The SETTINGS page's keys: dark, or lit like its chosen FINISH.
    void styleKey (juce::TextButton& button, bool primary)
    {
        button.setColour (juce::TextButton::buttonColourId, primary ? ParagonColours::accentDim.withAlpha (0.6f) : juce::Colour (0xff151217));
        button.setColour (juce::TextButton::textColourOffId, primary ? ParagonColours::accent : ParagonColours::text);
    }
}

UpdatePanel::UpdatePanel()
{
    notes.setMultiLine (true, true);
    notes.setReadOnly (true);
    notes.setScrollbarsShown (true);
    notes.setCaretVisible (false);
    notes.setFont (juce::FontOptions (13.5f));
    notes.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff09070a));
    notes.setColour (juce::TextEditor::outlineColourId, ParagonColours::panelEdge);
    notes.setColour (juce::TextEditor::focusedOutlineColourId, ParagonColours::panelEdge);
    notes.setColour (juce::TextEditor::textColourId, ParagonColours::text);
    addChildComponent (notes);

    styleKey (updateNow, true);
    for (auto* key : { &downloadOnly, &later, &checkAgain, &cancel, &openFolder })
        styleKey (*key, false);
    updateNow.setTooltip ("Downloads the new version and installs it when you close your DAW");
    downloadOnly.setTooltip ("Downloads the zip and shows it, to install yourself");
    later.setTooltip ("Back to the settings (the SETTINGS key stays lit while a newer version is out)");
    updateNow.onClick = [this] { updates->download (true); };
    downloadOnly.onClick = [this] { updates->download (false); };
    later.onClick = [this] { updates->dismiss(); };
    checkAgain.onClick = [this] { updates->check (false); };
    cancel.onClick = [this] { updates->cancelDownload(); };
    openFolder.onClick = [this] { updates->openFolder(); };
    for (auto* key : { &updateNow, &downloadOnly, &later, &checkAgain, &cancel, &openFolder })
        addChildComponent (*key);

    updates->addChangeListener (this);
    refresh();
}

UpdatePanel::~UpdatePanel()
{
    updates->removeChangeListener (this);
}

bool UpdatePanel::wantsToShow() const
{
    return updates->getState() != PluginUpdates::State::idle;
}

juce::String UpdatePanel::getTitle() const
{
    return updates->getTitle();
}

juce::String UpdatePanel::getMessage() const
{
    return updates->getMessage();
}

void UpdatePanel::refresh()
{
    using State = PluginUpdates::State;
    const auto state = updates->getState();
    const auto& answer = updates->getAnswer();
    const auto canDownload = answer.has_value() && answer->asset.has_value();

    const auto showNotes = state == State::ready || state == State::downloading;
    if (showNotes && answer.has_value())
    {
        const auto text = answer->notesText (PluginUpdates::source().notesEndAt);
        if (notes.getText() != text)
            notes.setText (text, false);
    }
    notes.setVisible (showNotes);
    updateNow.setVisible (state == State::ready && canDownload);
    downloadOnly.setVisible (state == State::ready && canDownload);
    later.setVisible (state != State::checking && state != State::downloading && state != State::idle);
    later.setButtonText (state == State::ready ? "LATER" : "CLOSE");
    checkAgain.setVisible (state == State::upToDate || state == State::failed);
    cancel.setVisible (state == State::downloading);
    openFolder.setVisible (state == State::copyByHand || state == State::downloaded);

    if (state == State::downloading)
        startTimerHz (15);
    else
        stopTimer();
    shownProgress = updates->getProgress();

    resized();
    repaint();
    if (onShowChanged)
        onShowChanged();
}

void UpdatePanel::timerCallback()
{
    // Repainted only when the bar has moved (the window's CPU rule).
    const auto p = updates->getProgress();
    if (std::abs (p - shownProgress) > 0.002)
    {
        shownProgress = p;
        repaint (progressArea.expanded (2));
    }
}

void UpdatePanel::paint (juce::Graphics& g)
{
    DockStyle::drawPanel (g, getLocalBounds().toFloat());

    g.setColour (updates->isUpdateReady() || updates->getState() == PluginUpdates::State::installed ? ParagonColours::accent : ParagonColours::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawFittedText (getTitle(), titleArea, juce::Justification::centredLeft, 1, 0.8f);

    g.setColour (ParagonColours::textDim);
    g.setFont (juce::FontOptions (13.5f));
    g.drawFittedText (getMessage(), messageArea, juce::Justification::topLeft, 4, 1.0f);

    if (updates->getState() == PluginUpdates::State::downloading)
    {
        const auto bar = progressArea.toFloat();
        g.setColour (juce::Colour (0xff09070a));
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (ParagonColours::panelEdge);
        g.drawRoundedRectangle (bar.reduced (0.5f), 4.0f, 1.0f);
        const auto p = updates->getProgress();
        const auto inner = bar.reduced (3.0f);
        if (p >= 0.0)
        {
            g.setColour (ParagonColours::accent);
            g.fillRoundedRectangle (inner.withWidth (juce::jmax (0.0f, inner.getWidth() * (float) p)), 3.0f);
            g.setColour (ParagonColours::text);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String (juce::roundToInt (p * 100.0)) + "%", bar.toNearestInt(), juce::Justification::centred, false);
        }
        else
        {
            g.setColour (ParagonColours::textDim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText ("DOWNLOADING...", bar.toNearestInt(), juce::Justification::centred, false);
        }
    }
}

void UpdatePanel::resized()
{
    auto area = getLocalBounds().reduced (28, 22);
    titleArea = area.removeFromTop (32);
    area.removeFromTop (6);
    messageArea = area.removeFromTop (getMessage().isEmpty() ? 0 : 58);   // (none: the notes move up)
    area.removeFromTop (8);

    auto keys = area.removeFromBottom (34);
    area.removeFromBottom (14);
    if (updates->getState() == PluginUpdates::State::downloading)
    {
        progressArea = area.removeFromBottom (22);
        area.removeFromBottom (12);
    }
    else
        progressArea = {};
    notes.setBounds (area);

    // The keys from the left, in the order they're read: the main choice first.
    for (auto* key : { &updateNow, &downloadOnly, &checkAgain, &openFolder, &cancel, &later })
        if (key->isVisible())
        {
            const auto width = key == &downloadOnly ? 170 : 140;
            key->setBounds (keys.removeFromLeft (width));
            keys.removeFromLeft (12);
        }
}
