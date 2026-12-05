cmake_minimum_required(VERSION 3.24)

# macOS: build one universal binary for Apple Silicon and Intel Macs.
# These must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")

project(ParagonX1 VERSION 0.57.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PARAGON_BUILD_TESTS "Build the unit tests" ON)

include(cmake/Dependencies.cmake)

juce_add_plugin(ParagonX1
    PRODUCT_NAME             "Paragon PR7-V" # the vocal version of Paragon PR7-G: its own name, bundle ID and plugin code, so the two install side by side
    COMPANY_NAME             "Paragon"
    BUNDLE_ID                "com.paragon.paragonpr7v"
    PLUGIN_MANUFACTURER_CODE Prgn     # four characters, at least one upper case
    PLUGIN_CODE              Pr7v     # four characters, exactly one upper case; never PR7-G's Px1a or PR7-B's Pr7b
    FORMATS                  VST3
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         TRUE    # MIDI CC 11 for the expression pedal
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    VST3_CATEGORIES          Fx Distortion
    COPY_PLUGIN_AFTER_BUILD  FALSE)

# Inter (SIL Open Font License, see resources/fonts/OFL-LICENSE.txt), built
# into the plugin so it looks the same on every computer, as in the mockup.
juce_add_binary_data(ParagonX1Fonts
    HEADER_NAME ParagonFonts.h
    NAMESPACE   ParagonFonts
    SOURCES
        resources/fonts/Inter-Regular.ttf
        resources/fonts/Inter-SemiBold.ttf
        resources/fonts/InterDisplay-BlackItalic.ttf)

target_sources(ParagonX1
    PRIVATE
        source/Parameters.cpp
        source/PluginProcessor.cpp
        source/PluginEditor.cpp
        source/PluginUpdates.cpp
        source/engine/Updates.cpp
        source/dsp/PitchDetector.cpp
        source/dsp/effects/CompGate.cpp
        source/dsp/effects/DeEsser.cpp
        source/dsp/effects/Aeon.cpp
        source/dsp/effects/Cyclone.cpp
        source/dsp/effects/Delay.cpp
        source/dsp/effects/Doubler.cpp
        source/dsp/effects/Mars.cpp
        source/dsp/effects/MarsModulation.cpp
        source/dsp/effects/HarmonyModulation.cpp
        source/dsp/effects/FilterPitch.cpp
        source/dsp/effects/GraphicEq.cpp
        source/dsp/effects/Harmony.cpp
        source/dsp/effects/LoFi.cpp
        source/dsp/effects/Vocoder.cpp
        source/dsp/effects/Glitch.cpp
        source/dsp/effects/PitchBlock.cpp
        source/dsp/effects/TalkBox.cpp
        source/dsp/effects/Modulation.cpp
        source/dsp/effects/PitchShifter.cpp
        source/dsp/effects/Reverb.cpp
        source/dsp/effects/Wah.cpp
        source/rigs/Rig.cpp
        source/rigs/FactoryRigs.cpp
        source/rigs/RigLibrary.cpp
        source/ui/LevelMeter.cpp
        source/ui/Logo.cpp
        source/ui/Footswitch.cpp
        source/ui/EffectPanel.cpp
        source/ui/RigBrowser.cpp
        source/ui/Icons.cpp
        source/ui/PedalBody.cpp
        source/ui/LedDisplay.cpp
        source/ui/SlotWindow.cpp
        source/ui/SignalChain.cpp
        source/ui/DockPanels.cpp
        source/ui/DoublerPanel.cpp
        source/ui/MarsPanel.cpp
        source/ui/NoteMapEditor.cpp
        source/ui/HarmonySnapshotsView.cpp
        source/ui/HarmonyModsView.cpp
        source/ui/VocoderBandsView.cpp
        source/ui/Faceplate.cpp
        source/ui/MarsModUi.cpp
        source/ui/MarsSlotsView.cpp
        source/ui/MarsSourcesView.cpp
        source/ui/GraphicEqPanel.cpp
        source/ui/HarmonyPanel.cpp
        source/ui/PerformanceControls.cpp
        source/ui/MainView.cpp
        source/ui/ParagonLookAndFeel.cpp
        source/ui/Finish.cpp
        source/ui/UpdatePanel.cpp)

target_include_directories(ParagonX1 PUBLIC source)

target_compile_definitions(ParagonX1
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=$<IF:$<PLATFORM_ID:Linux>,1,0>   # (0.57.0) HTTPS on Linux for CHECK FOR UPDATES (Windows uses WinINet)
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ParagonX1
    PRIVATE
        ParagonX1Fonts
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_warning_flags   # strict warnings for our code only
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# (0.57.0) CHECK FOR UPDATES: JUCE's web streams on Linux go through libcurl (libcurl4-openssl-dev).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(CURL REQUIRED)
    target_link_libraries(ParagonX1 PUBLIC CURL::libcurl)
endif()

if(PARAGON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
