#pragma once

#include "engine/Updates.h"

#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <memory>
#include <optional>

// CHECK FOR UPDATES (0.57.0, the owner asked for it in every PR7 plug-in, as the
// studio PR7-S has it): asks GitHub for PR7-V's releases, downloads the zip for
// this computer, and swaps the installed Paragon PR7-V.vst3 once the DAW quits.
//
// The engine (engine/Updates.h/.cpp) is PR7-S's, copied unchanged; this is what
// is PR7-V's own: where the releases are, the zips' names, the folders, the
// settings, and the plug-in's way of installing (a plug-in can't replace itself
// while the DAW has it loaded, and Windows locks the file, so a helper script
// waits for the DAW's process to end and then copies the new bundle over).
//
// One per DAW process (juce::SharedResourcePointer): every PR7-V window in the
// DAW shows the same check, and the processor keeps it alive, so closing the
// window during a check or a download neither stops it nor waits for it.
// Message thread only. Listeners hear every change (synchronously).
class PluginUpdates final : public juce::ChangeBroadcaster
{
public:
    enum class State
    {
        idle,           // nothing to show (a quiet check's "newer" only lights the keys)
        checking,       // asked, waiting for GitHub
        upToDate,       // UP TO DATE
        ready,          // "x.y.z IS READY": the notes and UPDATE / DOWNLOAD ONLY / LATER
        failed,         // the check didn't reach GitHub (why in the message)
        downloading,    // the progress bar and CANCEL
        downloaded,     // DOWNLOAD ONLY done: where the zip is
        waitingForHost, // THE UPDATE INSTALLS WHEN YOU CLOSE <DAW>
        copyByHand,     // the plug-in's folder can't be written: the unpacked folder opened
        installed,      // UPDATED TO x.y.z (once, after the next load)
        notInstalled    // the helper didn't copy it (its log named)
    };

    PluginUpdates();
    ~PluginUpdates() override;

    // PR7-V's releases: ARYEZ/Paragon-PR7-V, "-Windows-VST3.zip" / "-Linux-VST3.zip",
    // into Documents/Paragon/Paragon PR7-V/Updates.
    static paragon::updates::UpdateSource source();
    static constexpr auto bundleName = "Paragon PR7-V.vst3";

    // The .vst3 bundle a module (the plug-in's .dll / .so) is inside: the nearest folder
    // above it whose name ends in .vst3 (on Windows the module's own name ends in .vst3 too,
    // so it starts from the module's folder). None when it isn't in one.
    static juce::File findVst3Bundle (const juce::File& module);
    static juce::File installedBundle();   // the one this plug-in was loaded from
    static juce::String hostName();        // the DAW, in capitals ("CUBASE", "PARAGON PR7-S"; "YOUR DAW" when unknown)

    State getState() const noexcept { return state; }
    const std::optional<paragon::updates::Answer>& getAnswer() const noexcept { return answer; }
    juce::String getTitle() const;     // what the panel's heading says
    juce::String getMessage() const noexcept { return message; }   // the line under it
    double getProgress() const noexcept { return progress == nullptr ? 0.0 : progress->load(); }   // 0..1, -1 not known
    juce::File getFolder() const noexcept { return folder; }       // to open (copyByHand, downloaded)
    bool isUpdateReady() const noexcept;                           // a newer version found: the keys lit
    bool isChecking() const noexcept { return checkJob != nullptr; }

    void check (bool quiet);
    // The quiet check: at most once a day, when the setting is on, never in tests.
    // True if it started one.
    bool checkIfDue();
    void handleAnswer (const paragon::updates::Answer&, bool quiet);   // (public for the tests)
    void download (bool install);   // install: UPDATE (unpack, then the helper); else DOWNLOAD ONLY
    void cancelDownload();
    void dismiss();                 // LATER / CLOSE: nothing shown (the keys stay lit if newer)
    void openFolder() const;

    bool getAutoCheck() const;
    void setAutoCheck (bool);

    // When a window opens: after an update, "UPDATED TO x.y.z" once (or what went wrong),
    // and the version running noted. True if there is something to show.
    bool noteWindowOpened();

    // What the helper does once it has the unpacked folder (public for the tests): the
    // checks (bundle found, folder writable) and the script. `installedTo` is where the
    // plug-in is; `pid` the DAW's.
    void installFrom (const juce::File& unpacked, const juce::String& version, const juce::File& installedTo, int pid);

    // Tests: settings in a file of their own, and no network or quiet checks.
    static void useSettingsForTests (const juce::File&);
    static bool isTesting();
    static juce::File settingsFileForTests();
    void resetForTests();   // nothing shown, no answer, the tests' settings file emptied
    void setProgressForTests (double p) { if (progress != nullptr) progress->store (p); }

private:
    struct Downloaded
    {
        juce::File zip, unpacked;
        juce::String error;
    };

    std::shared_ptr<int> alive = std::make_shared<int> (0);   // (a job's late answer checks this is still here)
    State state = State::idle;
    std::optional<paragon::updates::Answer> answer;
    juce::String message;
    juce::File folder;
    bool checkIsQuiet = false;
    std::shared_ptr<std::atomic<double>> progress;
    std::unique_ptr<paragon::updates::Job<paragon::updates::Answer>> checkJob;
    std::unique_ptr<paragon::updates::Job<Downloaded>> downloadJob;
    std::vector<std::unique_ptr<paragon::updates::Job<Downloaded>>> cancelledJobs;   // (finish on their own; joined at the end)

    void setState (State, const juce::String& newMessage = {});
    void downloadFinished (const Downloaded&, bool install, const juce::String& version);
    std::unique_ptr<juce::PropertiesFile> openSettings() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginUpdates)
};
