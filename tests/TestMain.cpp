#include <catch2/catch_session.hpp>
#include <juce_events/juce_events.h>

#include "PluginUpdates.h"

int main (int argc, char* argv[])
{
    // JUCE classes such as AudioProcessorValueTreeState expect the message
    // manager to exist, as it does inside a real host.
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    // CHECK FOR UPDATES: its settings in a file of the tests' own (never the real one), and with
    // that, no network and no quiet checks (the tests hand answers in).
    const juce::TemporaryFile updateSettings (".updates");
    PluginUpdates::useSettingsForTests (updateSettings.getFile());
    return Catch::Session().run (argc, argv);
}
