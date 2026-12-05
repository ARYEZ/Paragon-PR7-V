// CHECK FOR UPDATES (0.57.0): engine/Updates.h (PR7-S's, copied unchanged) without a network, PR7-V's
// source, bundle and install plan, and the SETTINGS page with answers handed in. The engine tests are
// PR7-S's tests/UpdateTests.cpp (0.299.1) with PR7-V's names. `[.updates-live]` really asks GitHub
// (hidden: run it by hand).
#include <catch2/catch_test_macros.hpp>

#include "PluginUpdates.h"
#include "PluginProcessor.h"
#include "ui/MainView.h"

#include <thread>
#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

using namespace paragon::updates;

namespace
{
    // Shaped like GitHub's answer for this repository (fields we don't read left out): newest first,
    // a draft and a prerelease that mustn't count, the notes ending with the install text every
    // release repeats (.github/release-install.md).
    const char* releasesJson = R"([
      { "tag_name": "v0.60.0", "name": "Paragon PR7-V v0.60.0", "draft": true, "prerelease": false,
        "body": "a draft", "html_url": "https://example.com/draft", "assets": [] },
      { "tag_name": "v0.59.0-beta", "name": "beta", "draft": false, "prerelease": true,
        "body": "a prerelease", "html_url": "https://example.com/beta", "assets": [] },
      { "tag_name": "v0.58.0", "name": "Paragon PR7-V v0.58.0", "draft": false, "prerelease": false,
        "html_url": "https://github.com/ARYEZ/Paragon-PR7-V/releases/tag/v0.58.0",
        "body": "\n**Bold news.** The `code` and [a link](https://example.com).\n\n* one\n* two\n\n\n## Installing\n\nDownload the zip for your computer below.",
        "assets": [
          { "name": "ParagonPR7-V-v0.58.0-Linux-VST3.zip", "size": 9139773,
            "browser_download_url": "https://github.com/ARYEZ/Paragon-PR7-V/releases/download/v0.58.0/ParagonPR7-V-v0.58.0-Linux-VST3.zip" },
          { "name": "ParagonPR7-V-v0.58.0-Windows-VST3.zip", "size": 8371478,
            "browser_download_url": "https://github.com/ARYEZ/Paragon-PR7-V/releases/download/v0.58.0/ParagonPR7-V-v0.58.0-Windows-VST3.zip" } ] },
      { "tag_name": "v0.57.1", "name": "Paragon PR7-V v0.57.1", "draft": false, "prerelease": false,
        "body": "## 0.57.1\n- **Seven** things.\n\n## Installing\nnot this", "html_url": "x",
        "assets": [ { "name": "ParagonPR7-V-v0.57.1-Windows-VST3.zip", "size": 10, "browser_download_url": "w" } ] },
      { "tag_name": "v0.57.0", "name": "Paragon PR7-V v0.57.0", "draft": false, "prerelease": false,
        "body": "ours", "html_url": "y", "assets": [] },
      { "tag_name": "v0.56.2", "name": "old", "draft": false, "prerelease": false, "body": "older", "html_url": "z", "assets": [] }
    ])";

    UpdateSource sourceAt (const juce::String& version)
    {
        auto s = PluginUpdates::source();
        s.currentVersion = version;
        return s;
    }

    std::vector<Release> releases()
    {
        juce::String error;
        auto list = parseReleases (releasesJson, error);
        REQUIRE (error.isEmpty());
        return list;
    }

    juce::File makeTree (const juce::File& root, const juce::StringArray& files)
    {
        for (const auto& f : files)
        {
            const auto file = root.getChildFile (f);
            file.getParentDirectory().createDirectory();
            file.replaceWithText (f);
        }
        return root;
    }
}

//==============================================================================
TEST_CASE ("0.57.0: PR7-V's update source: its repository, zips, version and folder", "[updates]")
{
    const auto s = PluginUpdates::source();
    CHECK (s.repository == "ARYEZ/Paragon-PR7-V");
    CHECK (s.product == "Paragon PR7-V");
    CHECK (s.currentVersion == JucePlugin_VersionString);
    CHECK (s.releasesUrl() == "https://api.github.com/repos/ARYEZ/Paragon-PR7-V/releases?per_page=30");
    CHECK (s.assetEndingFor (Platform::windows) == "-Windows-VST3.zip");
    CHECK (s.assetEndingFor (Platform::linux) == "-Linux-VST3.zip");
    CHECK (s.assetEndingFor (Platform::mac).isEmpty());   // (no macOS since 0.47.0)
    CHECK (s.notesEndAt == "## Installing");             // (where .github/release-install.md starts)
    CHECK (s.downloadFolder == juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                   .getChildFile ("Paragon").getChildFile ("Paragon PR7-V").getChildFile ("Updates"));
    CHECK (juce::String (PluginUpdates::bundleName) == "Paragon PR7-V.vst3");
}

TEST_CASE ("0.57.0: versions compare number by number", "[updates]")
{
    CHECK (compareVersions ("0.56.2", "0.57.0") < 0);
    CHECK (compareVersions ("0.99.0", "1.0.0") < 0);
    CHECK (compareVersions ("0.9.10", "0.9.9") > 0);      // (not as text)
    CHECK (compareVersions ("v0.57.0", "0.57.0") == 0);
    CHECK (compareVersions ("1.2", "1.2.0") == 0);
    CHECK (compareVersions ("1.2.3-beta", "1.2.3") == 0);
    CHECK (versionOfTag ("v0.57.0") == "0.57.0");
    CHECK (versionNumbers ("garbage").empty());
}

TEST_CASE ("0.57.0: GitHub's releases read, drafts and prereleases left out", "[updates]")
{
    const auto list = releases();
    REQUIRE (list.size() == 4);
    CHECK (list[0].version == "0.58.0");
    CHECK (list[3].version == "0.56.2");
    REQUIRE (list[0].assets.size() == 2);
    CHECK (list[0].assets[1].size == 8371478);
    CHECK (list[0].assetEndingWith ("-Windows-VST3.zip")->name == "ParagonPR7-V-v0.58.0-Windows-VST3.zip");
    CHECK (list[0].assetEndingWith ("-macOS.zip") == nullptr);

    juce::String limited;
    CHECK (parseReleases (R"({ "message": "API rate limit exceeded" })", limited).empty());
    CHECK (limited.contains ("rate limit"));
    juce::String bad;
    CHECK (parseReleases ("<html>", bad).empty());
    CHECK (bad.isNotEmpty());
}

TEST_CASE ("0.57.0: the answer: newer or not, the notes since ours, the zip for this computer", "[updates]")
{
    const auto list = releases();
    const auto ours = answerFrom (sourceAt ("0.57.0"), list, Platform::windows);
    CHECK (ours.reached);
    CHECK (ours.newer);
    CHECK (ours.newest == "0.58.0");
    REQUIRE (ours.since.size() == 2);   // 0.58.0 and 0.57.1, not ours or older
    REQUIRE (ours.asset.has_value());
    CHECK (ours.asset->name == "ParagonPR7-V-v0.58.0-Windows-VST3.zip");
    CHECK (answerFrom (sourceAt ("0.57.0"), list, Platform::linux).asset->name == "ParagonPR7-V-v0.58.0-Linux-VST3.zip");
    const auto mac = answerFrom (sourceAt ("0.57.0"), list, Platform::mac);
    CHECK (! mac.asset.has_value());
    CHECK (mac.noAsset.contains ("macOS"));

    const auto notes = ours.notesText (PluginUpdates::source().notesEndAt);
    CHECK (notes.startsWith ("0.58.0\nBold news. The code and a link."));
    CHECK (notes.contains ("- one\n- two"));
    CHECK (notes.contains ("0.57.1\n0.57.1\n- Seven things."));
    CHECK (! notes.contains ("Download the zip"));
    CHECK (! notes.contains ("not this"));

    const auto upToDate = answerFrom (sourceAt ("0.58.0"), list, Platform::windows);
    CHECK (! upToDate.newer);
    CHECK (upToDate.since.empty());
    CHECK (! upToDate.asset.has_value());
    CHECK (! answerFrom (sourceAt ("0.60.0"), list, Platform::windows).newer);   // (ahead of the releases: a build here)
}

TEST_CASE ("0.57.0: the .vst3 bundle found from the plug-in's module path", "[updates]")
{
   #if JUCE_WINDOWS
    // Windows: the module is itself named .vst3, inside the bundle folder of the same name.
    CHECK (PluginUpdates::findVst3Bundle (juce::File ("C:\\Program Files\\Common Files\\VST3\\Paragon PR7-V.vst3\\Contents\\x86_64-win\\Paragon PR7-V.vst3"))
           == juce::File ("C:\\Program Files\\Common Files\\VST3\\Paragon PR7-V.vst3"));
   #else   // (juce::File reads a path of the other system as a relative one)
    CHECK (PluginUpdates::findVst3Bundle (juce::File ("/home/me/.vst3/Paragon PR7-V.vst3/Contents/x86_64-linux/Paragon PR7-V.so"))
           == juce::File ("/home/me/.vst3/Paragon PR7-V.vst3"));
    CHECK (PluginUpdates::findVst3Bundle (juce::File ("/usr/lib/something/libfoo.so")) == juce::File());
   #endif
    // A real bundle on disk, the way the module is found inside it.
    const juce::TemporaryFile temp;
    const auto bundle = temp.getFile().getChildFile ("VST3").getChildFile ("Paragon PR7-V.vst3");
    const auto module = bundle.getChildFile ("Contents").getChildFile ("x86_64-win").getChildFile ("Paragon PR7-V.vst3");
    REQUIRE (module.create().wasOk());
    CHECK (PluginUpdates::findVst3Bundle (module) == bundle);
    // The tests aren't in a bundle, so there's nothing to replace.
    CHECK (PluginUpdates::installedBundle() == juce::File());
    CHECK (PluginUpdates::hostName().isNotEmpty());
    CHECK (PluginUpdates::hostName() == PluginUpdates::hostName().toUpperCase());
}

TEST_CASE ("0.57.0: the helper scripts quote every path and wait for the DAW", "[updates]")
{
    HelperPlan plan;
    plan.copies.push_back ({ juce::File ("C:\\Users\\Me\\Documents\\Paragon\\Paragon PR7-V\\Updates\\0.58.0\\Paragon PR7-V.vst3"),
                             juce::File ("C:\\Program Files\\Common Files\\VST3\\Paragon PR7-V.vst3") });
    plan.waitForPid = 4321;
    plan.waitSeconds = 7 * 24 * 3600;
    plan.log = juce::File ("C:\\Users\\Me\\Documents\\Paragon\\Paragon PR7-V\\Updates\\update log.txt");
   #if JUCE_WINDOWS
    const auto windows = helperScript (plan, Platform::windows);
    CHECK (windows.contains ("tasklist /FI \"PID eq 4321\""));
    CHECK (windows.contains ("robocopy \"C:\\Users\\Me\\Documents\\Paragon\\Paragon PR7-V\\Updates\\0.58.0\\Paragon PR7-V.vst3\" "
                             "\"C:\\Program Files\\Common Files\\VST3\\Paragon PR7-V.vst3\" /E"));
    CHECK (windows.contains ("GEQ 604800"));
    CHECK (! windows.contains ("start \"\""));   // (a plug-in restarts nothing)
   #endif
   #if ! JUCE_WINDOWS
    HelperPlan linux;
    linux.copies.push_back ({ juce::File ("/home/me/Paragon/Updates/0.58.0/Paragon PR7-V.vst3"), juce::File ("/home/me/.vst3/it's here/Paragon PR7-V.vst3") });
    linux.waitForPid = 4321;
    linux.log = juce::File ("/home/me/update log.txt");
    const auto sh = helperScript (linux, Platform::linux);
    CHECK (sh.startsWith ("#!/bin/sh"));
    CHECK (sh.contains ("while kill -0 4321"));
    CHECK (sh.contains ("cp -a '/home/me/Paragon/Updates/0.58.0/Paragon PR7-V.vst3'/. '/home/me/.vst3/it'\\''s here/Paragon PR7-V.vst3'/"));
    CHECK (! sh.contains ("nohup '"));   // (nothing started afterwards)
   #endif
    CHECK (helperCommandLine ("C:\\Users\\me\\Documents\\Paragon\\Paragon PR7-V\\Updates\\update.cmd")
           == "/d /c \"\"C:\\Users\\me\\Documents\\Paragon\\Paragon PR7-V\\Updates\\update.cmd\"\"");   // (through cmd.exe, quoted twice)
}

TEST_CASE ("0.57.0: a release's zip unpacked and installed by the plan: the DAW waited for", "[updates]")
{
    const juce::TemporaryFile temp;
    const auto folder = temp.getFile();
    REQUIRE (folder.createDirectory());
    CHECK (canWriteTo (folder));
    CHECK (! canWriteTo (folder.getChildFile ("missing")));

    // A zip shaped as the release job makes it: "Paragon PR7-V.vst3" at the top.
    const auto source = makeTree (folder.getChildFile ("source"), { "Paragon PR7-V.vst3/Contents/x86_64-win/Paragon PR7-V.vst3",
                                                                    "Paragon PR7-V.vst3/Contents/Resources/moduleinfo.json" });
    juce::ZipFile::Builder builder;
    for (const auto& entry : juce::RangedDirectoryIterator (source, true, "*", juce::File::findFiles))
        builder.addFile (entry.getFile(), 6, entry.getFile().getRelativePathFrom (source).replaceCharacter ('\\', '/'));
    const auto zip = folder.getChildFile ("ParagonPR7-V-v0.58.0-Windows-VST3.zip");
    {
        juce::FileOutputStream out (zip);
        REQUIRE (builder.writeToStream (out, nullptr));
    }
    const auto unpacked = folder.getChildFile ("0.58.0");
    juce::String error;
    REQUIRE (extractZip (zip, unpacked, error));
    CHECK (findFileNamed (unpacked, "moduleinfo.json").existsAsFile());

    PluginUpdates updates;
    updates.resetForTests();

    // Installed somewhere it can write: the helper's plan is made and the DAW waited for.
    const auto installed = makeTree (folder.getChildFile ("VST3").getChildFile ("Paragon PR7-V.vst3"), { "Contents/x86_64-win/Paragon PR7-V.vst3" });
    updates.handleAnswer (answerFrom (sourceAt ("0.1.0"), releases()), true);
    CHECK (updates.isUpdateReady());
    updates.installFrom (unpacked, "0.58.0", installed, 4321);
    CHECK (updates.getState() == PluginUpdates::State::waitingForHost);
    CHECK (updates.getTitle() == "THE UPDATE INSTALLS WHEN YOU CLOSE " + PluginUpdates::hostName());
    CHECK (updates.getMessage().contains (installed.getFullPathName()));
    CHECK (updates.getFolder() == unpacked);
    CHECK (! updates.isUpdateReady());   // (nothing more to do: the keys go out)
    updates.dismiss();
    CHECK (updates.getState() == PluginUpdates::State::waitingForHost);   // (LATER can't undo it)
    updates.resetForTests();
}

TEST_CASE ("0.57.0: not writable or not found: copy by hand, the unpacked folder named", "[updates]")
{
    const juce::TemporaryFile temp;
    const auto folder = temp.getFile();
    const auto unpacked = makeTree (folder.getChildFile ("0.58.0"), { "Paragon PR7-V.vst3/Contents/x86_64-win/Paragon PR7-V.vst3" });
    PluginUpdates updates;
    updates.resetForTests();

    updates.installFrom (unpacked, "0.58.0", folder.getChildFile ("nowhere").getChildFile ("Paragon PR7-V.vst3"), 4321);
    CHECK (updates.getState() == PluginUpdates::State::copyByHand);
    CHECK (updates.getMessage().contains ("Couldn't find where Paragon PR7-V is installed"));
    CHECK (updates.getFolder() == unpacked);

    // A zip without the bundle says so.
    PluginUpdates empty;
    const auto nothing = makeTree (folder.getChildFile ("empty"), { "readme.txt" });
    empty.installFrom (nothing, "0.58.0", unpacked.getChildFile ("Paragon PR7-V.vst3"), 4321);
    CHECK (empty.getState() == PluginUpdates::State::copyByHand);
    CHECK (empty.getMessage().contains ("has no Paragon PR7-V.vst3"));

   #if ! JUCE_WINDOWS
    // A folder that can't be written (C:\Program Files\Common Files\VST3 without admin rights). Root writes anywhere.
    if (geteuid() != 0)
    {
        const auto locked = makeTree (folder.getChildFile ("locked").getChildFile ("Paragon PR7-V.vst3"), { "Contents/x.so" });
        REQUIRE (locked.setReadOnly (true, false));
        PluginUpdates readOnly;
        readOnly.installFrom (unpacked, "0.58.0", locked, 4321);
        CHECK (readOnly.getState() == PluginUpdates::State::copyByHand);
        CHECK (readOnly.getMessage().contains ("administrator rights"));
        locked.setReadOnly (false, false);
    }
   #endif
}

TEST_CASE ("0.57.0: after the next load, UPDATED TO once, or what went wrong", "[updates]")
{
    const juce::String current = JucePlugin_VersionString;
    // (Each PluginUpdates reads and writes the tests' settings file, as windows opened one after another would.)
    PluginUpdates first;
    first.resetForTests();
    first.setAutoCheck (false);
    CHECK (! first.getAutoCheck());
    first.setAutoCheck (true);
    CHECK (first.getAutoCheck());

    // First window ever: nothing to say; the version noted.
    CHECK (! first.noteWindowOpened());
    PluginUpdates again;
    CHECK (! again.noteWindowOpened());   // (same version: nothing)
    CHECK (again.getState() == PluginUpdates::State::idle);

    // The helper copied the new version over, and the DAW loads it: UPDATED TO, once.
    {
        const juce::TemporaryFile unpackedTemp;
        const auto unpacked = makeTree (unpackedTemp.getFile(), { "Paragon PR7-V.vst3/Contents/x" });
        const auto installed = makeTree (unpackedTemp.getFile().getChildFile ("VST3").getChildFile ("Paragon PR7-V.vst3"), { "Contents/x" });
        PluginUpdates updater;
        updater.installFrom (unpacked, current, installed, currentProcessId() + 1);   // (as if from the DAW's last run)
        REQUIRE (updater.getState() == PluginUpdates::State::waitingForHost);
    }
    PluginUpdates afterRestart;
    CHECK (afterRestart.noteWindowOpened());
    CHECK (afterRestart.getState() == PluginUpdates::State::installed);
    CHECK (afterRestart.getTitle() == "UPDATED TO " + current);
    PluginUpdates nextWindow;
    CHECK (! nextWindow.noteWindowOpened());   // (once)

    // The helper didn't copy it (the version is still the old one, a new DAW session): said so, with the log.
    {
        const juce::TemporaryFile unpackedTemp;
        const auto unpacked = makeTree (unpackedTemp.getFile(), { "Paragon PR7-V.vst3/Contents/x" });
        const auto installed = makeTree (unpackedTemp.getFile().getChildFile ("VST3").getChildFile ("Paragon PR7-V.vst3"), { "Contents/x" });
        PluginUpdates updater;
        updater.installFrom (unpacked, "999.0.0", installed, currentProcessId() + 1);
    }
    PluginUpdates failed;
    CHECK (failed.noteWindowOpened());
    CHECK (failed.getState() == PluginUpdates::State::notInstalled);
    CHECK (failed.getMessage().contains ("update log.txt"));
    CHECK (failed.getMessage().contains ("999.0.0"));

    // Still the same DAW session: the helper is still waiting, nothing is shown as an error.
    {
        const juce::TemporaryFile unpackedTemp;
        const auto unpacked = makeTree (unpackedTemp.getFile(), { "Paragon PR7-V.vst3/Contents/x" });
        const auto installed = makeTree (unpackedTemp.getFile().getChildFile ("VST3").getChildFile ("Paragon PR7-V.vst3"), { "Contents/x" });
        PluginUpdates updater;
        updater.installFrom (unpacked, "999.0.0", installed, currentProcessId());
    }
    PluginUpdates sameSession;
    CHECK (! sameSession.noteWindowOpened());
    CHECK (sameSession.getState() == PluginUpdates::State::waitingForHost);

    // Updated by hand (no helper): the version went up since the last window, UPDATED TO once.
    sameSession.resetForTests();
    {
        juce::PropertiesFile settings (PluginUpdates::settingsFileForTests(), {});
        settings.setValue ("updateLastVersion", "0.1.0");
        settings.saveIfNeeded();
    }
    PluginUpdates byHand;
    CHECK (byHand.noteWindowOpened());
    CHECK (byHand.getTitle() == "UPDATED TO " + current);
    PluginUpdates thenAgain;
    CHECK (! thenAgain.noteWindowOpened());
    thenAgain.resetForTests();
}

TEST_CASE ("0.57.0: the SETTINGS page's key and panel, with answers handed in", "[updates][ui]")
{
    ParagonX1AudioProcessor processor;
    MainView view (processor);
    view.setSize (MainView::width, MainView::height);
    juce::SharedResourcePointer<PluginUpdates> updates;   // (the one the page and the view show)
    updates->resetForTests();
    SettingsPage page (processor);
    page.setSize (1500, 700);
    CHECK (page.getCheckUpdatesKey().getButtonText() == "CHECK FOR UPDATES");
    CHECK (! updates->checkIfDue());   // (never in tests)
    CHECK (page.getAutoUpdatesToggle().getToggleState());

    const auto list = releases();
    const auto newer = answerFrom (sourceAt ("0.1.0"), list);
    const auto same = answerFrom (sourceAt ("999.0.0"), list);

    // A quiet check finding nothing: nothing shown, nothing lit.
    updates->handleAnswer (same, true);
    CHECK (updates->getState() == PluginUpdates::State::idle);
    CHECK (! page.getUpdatePanel().isVisible());
    CHECK (! view.isSettingsLit());
    {
        // A quiet check finding a newer one: SETTINGS and the key lit, no panel.
        updates->handleAnswer (newer, true);
        CHECK (! page.getUpdatePanel().isVisible());
        CHECK (updates->isUpdateReady());
        CHECK (page.getCheckUpdatesKey().getButtonText() == "UPDATE READY");
        CHECK (view.isSettingsLit());
        CHECK (! view.isShowingSettings());   // (only lit: nothing jumps)

        // Asked (the lit key): the panel with the notes and the three choices.
        page.getCheckUpdatesKey().onClick();
        auto& panel = page.getUpdatePanel();
        CHECK (panel.isVisible());
        CHECK (panel.getTitle() == "0.58.0 IS READY");
        CHECK (panel.getNotes().contains ("Bold news."));
        CHECK (panel.getUpdateKey().isVisible());
        CHECK (panel.getDownloadKey().isVisible());
        CHECK (panel.getLaterKey().isVisible());
        CHECK (panel.getLaterKey().getButtonText() == "LATER");
        CHECK (! panel.getCheckAgainKey().isVisible());

        // DOWNLOAD: the progress bar and CANCEL (the tests start no download); CANCEL back to the choices.
        panel.getUpdateKey().onClick();
        CHECK (updates->getState() == PluginUpdates::State::downloading);
        CHECK (panel.getCancelKey().isVisible());
        CHECK (! panel.getUpdateKey().isVisible());
        CHECK (! panel.getLaterKey().isVisible());
        panel.getCancelKey().onClick();
        CHECK (updates->getState() == PluginUpdates::State::ready);
        CHECK (panel.getMessage().contains ("cancelled"));

        // LATER: the panel goes, the key stays lit.
        panel.getLaterKey().onClick();
        CHECK (! panel.isVisible());
        CHECK (page.getCheckUpdatesKey().getButtonText() == "UPDATE READY");

        // Up to date and failed.
        updates->handleAnswer (same, false);
        CHECK (panel.isVisible());
        CHECK (panel.getTitle() == "UP TO DATE");
        CHECK (panel.getCheckAgainKey().isVisible());
        CHECK (panel.getLaterKey().getButtonText() == "CLOSE");
        CHECK (! updates->isUpdateReady());
        CHECK (! view.isSettingsLit());
        Answer failed;
        failed.error = "Couldn't reach GitHub (no internet, or it's blocked)";
        updates->handleAnswer (failed, false);
        CHECK (panel.getTitle() == "COULDN'T CHECK FOR UPDATES");
        CHECK (panel.getMessage().contains ("Couldn't reach GitHub"));

        // CHECK AGAIN: CHECKING... (the tests ask nothing; the answer is handed in).
        panel.getCheckAgainKey().onClick();
        CHECK (panel.getTitle() == "CHECKING...");
        updates->handleAnswer (same, false);
        panel.getLaterKey().onClick();
        CHECK (! panel.isVisible());

        // The toggle is the saved setting.
        page.getAutoUpdatesToggle().setToggleState (false, juce::dontSendNotification);
        page.getAutoUpdatesToggle().onClick();
        CHECK (! updates->getAutoCheck());
        updates->setAutoCheck (true);
        CHECK (page.getAutoUpdatesToggle().getToggleState());
    }
    updates->resetForTests();
}

TEST_CASE ("0.57.0: GitHub really asked (needs the internet)", "[.updates-live]")
{
    auto source = PluginUpdates::source();
    source.currentVersion = "0.1.0";
    const auto answer = checkReleases (source);
    INFO (answer.error);
    REQUIRE (answer.reached);
    CHECK (answer.newer);
    CHECK (compareVersions (answer.newest, "0.56.2") >= 0);
    REQUIRE (answer.asset.has_value());
    CHECK (answer.asset->size > 1000000);
    std::printf ("Newest: %s, %d newer releases, this computer's zip: %s (%lld bytes)\nNotes of the newest:\n%s\n",
                 answer.newest.toRawUTF8(), (int) answer.since.size(), answer.asset->name.toRawUTF8(), (long long) answer.asset->size,
                 plainNotes (answer.since.front().notes, source.notesEndAt).substring (0, 600).toRawUTF8());
}

//==============================================================================
// GitHub's web pages when its API says no (Updates.cpp, the family's copy): the API answers 60 requests an hour
// per internet address, shared by every family app on the computer and PR7-U, which asks for all of them at once.
TEST_CASE ("Updates: the web pages stand in when GitHub's API says no", "[updates]")
{
    using namespace paragon::updates;
    const juce::String repo = "ARYEZ/Paragon-Example";

    // The latest release's page names its tag; a repository without one shows its releases list instead.
    REQUIRE (tagFromReleasePage ("<head><meta property=\"og:url\" content=\"/ARYEZ/Paragon-Example/releases/tag/v1.4.0\" />")
             == "v1.4.0");
    REQUIRE (tagFromReleasePage ("<meta property=\"og:url\" content=\"/ARYEZ/Paragon-Example/releases\" />").isEmpty());
    REQUIRE (tagFromReleasePage ("<html>nothing</html>").isEmpty());

    // The files list: every download link once (sizes aren't on the page).
    const auto files = assetsFromFilesList (
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip\" rel=\"nofollow\">"
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip\">"
        "<a href=\"/ARYEZ/Paragon-Example/archive/refs/tags/v1.4.0.zip\">"
        "<a href=\"/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Linux-VST3.zip\">");
    REQUIRE (files.size() == 2);
    CHECK (files[0].name == "Example-v1.4.0-Windows-VST3.zip");
    CHECK (files[0].url == "https://github.com/ARYEZ/Paragon-Example/releases/download/v1.4.0/Example-v1.4.0-Windows-VST3.zip");
    CHECK (files[0].size == 0);

    // The tag's CHANGELOG.md: each version's notes; nothing newer than the tag; the files on the tag's release.
    const juce::String changelog = "# Changelog\n\n## 1.5.0\n\n- Not out yet\n\n## 1.4.0\n\n- **New** sound\n- A fix\n\n"
                                   "## 1.3.2\n\n- Older\n\n## 1.2.0\n\n- Oldest\n";
    const auto releases = releasesFromChangelog (changelog, "v1.4.0", files, repo);
    REQUIRE (releases.size() == 3);
    CHECK (releases[0].version == "1.4.0");
    CHECK (releases[0].notes == "- **New** sound\n- A fix");
    CHECK (releases[0].page == "https://github.com/ARYEZ/Paragon-Example/releases/tag/v1.4.0");
    CHECK (releases[0].assets.size() == 2);
    CHECK (releases[1].version == "1.3.2");
    CHECK (releases[1].assets.empty());

    // The answer from them is the API's: every newer version's notes, the zip for this computer.
    UpdateSource source;
    source.repository = repo;
    source.product = "Paragon Example";
    source.currentVersion = "1.3.0";
    source.windowsAsset = "-Windows-VST3.zip";
    source.linuxAsset = "-Linux-VST3.zip";
    const auto answer = answerFrom (source, releases, Platform::windows);
    CHECK (answer.reached);
    CHECK (answer.newer);
    CHECK (answer.newest == "1.4.0");
    CHECK (answer.since.size() == 2);
    REQUIRE (answer.asset.has_value());
    CHECK (answer.asset->name == "Example-v1.4.0-Windows-VST3.zip");
    CHECK (answer.notesText().contains ("1.3.2"));

    // A CHANGELOG without the tag's section (or none at all): the release is still offered, without notes.
    const auto bare = releasesFromChangelog ({}, "v2.0.0", files, repo);
    REQUIRE (bare.size() == 1);
    CHECK (bare[0].version == "2.0.0");
    CHECK (bare[0].assets.size() == 2);

    CHECK (source.latestPageUrl() == "https://github.com/ARYEZ/Paragon-Example/releases/latest");
    CHECK (source.filesListUrl ("v1.4.0") == "https://github.com/ARYEZ/Paragon-Example/releases/expanded_assets/v1.4.0");
    CHECK (source.changelogUrl ("v1.4.0") == "https://raw.githubusercontent.com/ARYEZ/Paragon-Example/v1.4.0/CHANGELOG.md");
}
