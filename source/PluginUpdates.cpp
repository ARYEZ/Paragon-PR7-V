#include "PluginUpdates.h"

#include <juce_audio_processors/juce_audio_processors.h>

using namespace paragon::updates;

namespace
{
    // In a file of its own beside Finish's "Paragon PR7-V.settings" (each opens its
    // file, changes it and saves it, so two in one file could undo each other).
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Paragon PR7-V";
        options.folderName = "Paragon";
        options.filenameSuffix = "updates";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    juce::File& testSettingsFile()
    {
        static juce::File file;
        return file;
    }

    constexpr auto autoKey = "updateCheckAuto";
    constexpr auto lastCheckKey = "updateCheckLast";
    constexpr auto lastVersionKey = "updateLastVersion";   // the version the last window opened with
    constexpr auto pendingKey = "updatePending";           // the version the helper is waiting to copy
    constexpr auto pendingPidKey = "updatePendingPid";     // ... for this process (the DAW) to end
    constexpr auto dayMs = (juce::int64) 24 * 60 * 60 * 1000;
}

//==============================================================================
PluginUpdates::PluginUpdates() = default;

PluginUpdates::~PluginUpdates()
{
    // (Each job cancels and waits for its thread: a download stops at its next read.)
    checkJob.reset();
    downloadJob.reset();
    cancelledJobs.clear();
}

UpdateSource PluginUpdates::source()
{
    UpdateSource s;
    s.repository = "ARYEZ/Paragon-PR7-V";
    s.product = "Paragon PR7-V";
    s.currentVersion = JucePlugin_VersionString;
    // As the releases attach them: ParagonPR7-V-v0.57.0-Windows-VST3.zip, ...-Linux-VST3.zip (no macOS since 0.47.0).
    s.windowsAsset = "-Windows-VST3.zip";
    s.linuxAsset = "-Linux-VST3.zip";
    s.macAsset = {};
    s.userAgent = "Paragon-PR7-V updater";
    s.downloadFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                           .getChildFile ("Paragon").getChildFile ("Paragon PR7-V").getChildFile ("Updates");
    return s;
}

juce::File PluginUpdates::findVst3Bundle (const juce::File& module)
{
    for (auto f = module.getParentDirectory(); f != f.getParentDirectory(); f = f.getParentDirectory())
        if (f.getFileExtension().equalsIgnoreCase (".vst3"))
            return f;
    return {};
}

juce::File PluginUpdates::installedBundle()
{
    // In a plug-in, JUCE's "current executable" is the module itself (the .dll / .so), not the DAW.
    return findVst3Bundle (juce::File::getSpecialLocation (juce::File::currentExecutableFile));
}

juce::String PluginUpdates::hostName()
{
    auto name = juce::String (juce::PluginHostType().getHostDescription());
    if (name.isEmpty() || name == "Unknown")
        name = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileNameWithoutExtension();
    return name.isEmpty() ? juce::String ("YOUR DAW") : name.toUpperCase();
}

//==============================================================================
void PluginUpdates::useSettingsForTests (const juce::File& file)
{
    testSettingsFile() = file;
}

bool PluginUpdates::isTesting()
{
    return testSettingsFile() != juce::File();
}

juce::File PluginUpdates::settingsFileForTests()
{
    return testSettingsFile();
}

void PluginUpdates::resetForTests()
{
    jassert (isTesting());
    testSettingsFile().deleteFile();
    answer.reset();
    checkIsQuiet = false;
    setState (State::idle);
}

std::unique_ptr<juce::PropertiesFile> PluginUpdates::openSettings() const
{
    if (isTesting())
        return std::make_unique<juce::PropertiesFile> (testSettingsFile(), juce::PropertiesFile::Options());
    return std::make_unique<juce::PropertiesFile> (settingsOptions());
}

bool PluginUpdates::getAutoCheck() const
{
    return openSettings()->getBoolValue (autoKey, true);
}

void PluginUpdates::setAutoCheck (bool on)
{
    auto settings = openSettings();
    settings->setValue (autoKey, on);
    settings->saveIfNeeded();
    sendSynchronousChangeMessage();
}

//==============================================================================
void PluginUpdates::setState (State newState, const juce::String& newMessage)
{
    state = newState;
    message = newMessage;
    sendSynchronousChangeMessage();
}

bool PluginUpdates::isUpdateReady() const noexcept
{
    return answer.has_value() && answer->reached && answer->newer
        && state != State::waitingForHost && state != State::installed;
}

juce::String PluginUpdates::getTitle() const
{
    const juce::String newest = answer.has_value() ? answer->newest : juce::String();
    switch (state)
    {
        case State::idle:           return "CHECK FOR UPDATES";
        case State::checking:       return "CHECKING...";
        case State::upToDate:       return "UP TO DATE";
        case State::ready:          return newest + " IS READY";
        case State::failed:         return "COULDN'T CHECK FOR UPDATES";
        case State::downloading:    return "DOWNLOADING " + newest + "...";
        case State::downloaded:     return newest + " DOWNLOADED";
        case State::waitingForHost: return "THE UPDATE INSTALLS WHEN YOU CLOSE " + hostName();
        case State::copyByHand:     return "COPY THE UPDATE BY HAND";
        case State::installed:      return "UPDATED TO " + source().currentVersion;
        case State::notInstalled:   return "THE UPDATE WASN'T INSTALLED";
    }
    return {};
}

bool PluginUpdates::checkIfDue()
{
    if (isTesting() || checkJob != nullptr || state != State::idle || ! getAutoCheck())
        return false;
    auto settings = openSettings();
    const auto last = settings->getValue (lastCheckKey, "0").getLargeIntValue();
    if (juce::Time::currentTimeMillis() - last < dayMs)
        return false;
    check (true);
    return true;
}

void PluginUpdates::check (bool quiet)
{
    if (state == State::downloading || state == State::waitingForHost)
        return;
    if (checkJob != nullptr)
    {
        // A quiet check running when CHECK FOR UPDATES is pressed: its answer is shown.
        if (! quiet && checkIsQuiet)
        {
            checkIsQuiet = false;
            setState (State::checking);
        }
        return;
    }
    {
        auto settings = openSettings();
        settings->setValue (lastCheckKey, juce::String (juce::Time::currentTimeMillis()));
        settings->saveIfNeeded();
    }
    checkIsQuiet = quiet;
    if (! quiet)
        setState (State::checking);
    if (isTesting())
        return;   // (the tests hand the answer in with handleAnswer)
    const auto s = source();
    checkJob = std::make_unique<Job<Answer>> (
        [s] (const std::atomic<bool>& cancelled) { return checkReleases (s, &cancelled); },
        [this] (Answer result)
        {
            juce::MessageManager::callAsync ([token = std::weak_ptr<int> (alive), this]
            {
                if (! token.expired())
                    checkJob.reset();
            });
            handleAnswer (result, checkIsQuiet);
        });
}

void PluginUpdates::handleAnswer (const Answer& result, bool quiet)
{
    checkIsQuiet = false;
    if (result.reached)
        answer = result;
    if (quiet)
    {
        // A quiet check shows nothing: a newer version only lights the keys.
        sendSynchronousChangeMessage();
        return;
    }
    if (! result.reached)
        setState (State::failed, result.error);
    else if (result.newer)
        setState (State::ready, result.asset.has_value() ? juce::String() : result.noAsset);
    else
        setState (State::upToDate, "Paragon PR7-V " + source().currentVersion + " is the newest version.");
}

void PluginUpdates::dismiss()
{
    if (state == State::downloading || state == State::checking)
        return;
    // (Waiting for the DAW to close stays as it is: there's nothing to undo.)
    if (state == State::waitingForHost)
    {
        sendSynchronousChangeMessage();
        return;
    }
    setState (State::idle);
}

void PluginUpdates::openFolder() const
{
    if (isTesting())
        return;   // (the tests open nothing on the desktop)
    if (folder.isDirectory())
        folder.startAsProcess();
    else if (folder.existsAsFile())
        folder.revealToUser();
}

//==============================================================================
void PluginUpdates::download (bool install)
{
    if (! answer.has_value() || ! answer->asset.has_value() || downloadJob != nullptr || state == State::waitingForHost)
        return;
    const auto s = source();
    const auto asset = *answer->asset;
    const auto version = answer->newest;
    progress = std::make_shared<std::atomic<double>> (0.0);
    setState (State::downloading, asset.name);
    if (isTesting())
        return;
    auto shared = progress;
    downloadJob = std::make_unique<Job<Downloaded>> (
        [s, asset, version, install, shared] (const std::atomic<bool>& cancelled)
        {
            Downloaded result;
            result.zip = downloadAsset (asset, s.downloadFolder, s, result.error, &cancelled,
                                        [shared] (double p) { shared->store (p); });
            if (result.error.isEmpty() && install && ! cancelled)
            {
                const auto into = s.downloadFolder.getChildFile (version);
                if (extractZip (result.zip, into, result.error))
                    result.unpacked = into;
            }
            return result;
        },
        [this, install, version] (Downloaded result)
        {
            juce::MessageManager::callAsync ([token = std::weak_ptr<int> (alive), this]
            {
                if (! token.expired())
                    downloadJob.reset();
            });
            downloadFinished (result, install, version);
        });
}

void PluginUpdates::cancelDownload()
{
    if (state != State::downloading)
        return;
    if (downloadJob != nullptr)
    {
        // Its answer never comes now; the thread deletes the part-file at its next read and ends.
        downloadJob->cancel();
        cancelledJobs.push_back (std::move (downloadJob));
    }
    setState (State::ready, "The download was cancelled. Nothing was changed.");
}

void PluginUpdates::downloadFinished (const Downloaded& result, bool install, const juce::String& version)
{
    if (result.error.isNotEmpty())
    {
        setState (State::ready, "The download didn't finish: " + result.error + ". Nothing was changed.");
        return;
    }
    if (! install)
    {
        folder = result.zip;
        openFolder();   // (shows the zip in its folder)
        setState (State::downloaded, result.zip.getFullPathName());
        return;
    }
    installFrom (result.unpacked, version, installedBundle(), currentProcessId());
}

void PluginUpdates::installFrom (const juce::File& unpacked, const juce::String& version, const juce::File& installedTo, int pid)
{
    folder = unpacked;
    // The new bundle: at the zip's top level as the releases pack it, else wherever it is inside.
    auto newBundle = unpacked.getChildFile (bundleName);
    if (! newBundle.isDirectory())
        for (const auto& entry : juce::RangedDirectoryIterator (unpacked, true, "*.vst3", juce::File::findDirectories))
        {
            newBundle = entry.getFile();
            break;
        }
    if (! newBundle.isDirectory())
    {
        setState (State::copyByHand, "The download has no " + juce::String (bundleName) + " in it. Its files are in "
                                         + unpacked.getFullPathName() + ".");
        openFolder();
        return;
    }
    folder = newBundle.getParentDirectory();
    if (! installedTo.isDirectory())
    {
        setState (State::copyByHand, "Couldn't find where Paragon PR7-V is installed. Close " + hostName() + ", then copy "
                                         + bundleName + " from the folder just opened into your VST3 folder.");
        openFolder();
        return;
    }
    if (! canWriteTo (installedTo))
    {
        // C:\Program Files\Common Files\VST3 needs administrator rights.
        setState (State::copyByHand, "Paragon PR7-V is in " + installedTo.getParentDirectory().getFullPathName()
                                         + ", which needs administrator rights to change. Close " + hostName() + ", then copy "
                                         + bundleName + " from the folder just opened into it (Windows asks for permission).");
        openFolder();
        return;
    }

    HelperPlan plan;
    plan.copies.push_back ({ newBundle, installedTo });
    plan.waitForPid = pid;              // the DAW's: nothing is copied while it runs
    plan.waitSeconds = 7 * 24 * 3600;   // (a DAW can stay open for days; then the helper gives up, its log says so)
    plan.log = source().downloadFolder.getChildFile ("update log.txt");
    juce::String error;
    if (! isTesting() && ! startHelper (plan, source().downloadFolder, error))   // (the tests never start it)
    {
        setState (State::copyByHand, "Couldn't start the installer (" + error + "). Close " + hostName() + ", then copy "
                                         + bundleName + " from the folder just opened over " + installedTo.getFullPathName() + ".");
        openFolder();
        return;
    }
    auto settings = openSettings();
    settings->setValue (pendingKey, version);
    settings->setValue (pendingPidKey, pid);
    settings->saveIfNeeded();
    setState (State::waitingForHost,
              "Paragon PR7-V " + version + " is unpacked. A small installer waits for " + hostName()
              + " to close, then copies it over " + installedTo.getFullPathName()
              + (thisPlatform() == Platform::windows ? juce::String (" (leave its black window open).") : juce::String (".")));
}

//==============================================================================
bool PluginUpdates::noteWindowOpened()
{
    auto settings = openSettings();
    const juce::String current = source().currentVersion;
    const auto pending = settings->getValue (pendingKey);
    const auto last = settings->getValue (lastVersionKey);
    settings->setValue (lastVersionKey, current);
    auto show = false;
    if (state == State::idle)
    {
        if (pending.isNotEmpty())
        {
            if (compareVersions (current, pending) >= 0)
            {
                settings->removeValue (pendingKey);
                settings->removeValue (pendingPidKey);
                setState (State::installed, "What's new is in the release notes on GitHub.");
                show = true;
            }
            else if (settings->getIntValue (pendingPidKey) == currentProcessId())
            {
                // Still the same DAW session: the helper is still waiting for it to close.
                setState (State::waitingForHost, "Paragon PR7-V " + pending + " is unpacked and waits for " + hostName() + " to close.");
            }
            else
            {
                settings->removeValue (pendingKey);
                settings->removeValue (pendingPidKey);
                setState (State::notInstalled, "This is still " + current + ", not " + pending + ". What happened is in "
                                                   + source().downloadFolder.getChildFile ("update log.txt").getFullPathName() + ".");
                show = true;
            }
        }
        else if (last.isNotEmpty() && compareVersions (current, last) > 0)
        {
            setState (State::installed, {});   // (updated by hand)
            show = true;
        }
    }
    settings->saveIfNeeded();
    return show;
}
