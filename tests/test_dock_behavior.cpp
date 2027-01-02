#include "doctest/doctest.h"
#include "ChapterTiming.hpp"
#include "ChapterKeep.hpp"
#include "SceneResume.hpp"

#include <fstream>
#include <iterator>
#include <string>

// Source-inspection guards for the 1.3 fixes. They pin decisions that cannot be
// exercised without a running OBS and a Qt event loop; the behaviour they
// protect is described in each case, so a future change either keeps the
// decision or has to argue with the comment.
namespace {
std::string readSource(const char* relativePath) {
    std::ifstream input(std::string(PLD_SOURCE_DIR) + "/" + relativePath);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

std::string bodyOf(const std::string& source, const std::string& signature) {
    const auto start = source.find(signature);
    if (start == std::string::npos) return {};
    const auto open = source.find('{', start);
    if (open == std::string::npos) return {};
    int depth = 0;
    for (auto i = open; i < source.size(); ++i) {
        if (source[i] == '{') ++depth;
        else if (source[i] == '}' && --depth == 0) return source.substr(open, i - open + 1);
    }
    return {};
}
} // namespace

// F-1. OBS's VLC source has no local_file setting: it reads a "playlist" array
// of {value: path} objects. Writing local_file on it is accepted silently and
// changes nothing, so binding a VLC source produced a deck whose every button
// appeared to work and never altered what was playing.
TEST_CASE("the VLC source is driven through its playlist array, not local_file") {
    const std::string controller = readSource("src/plugin/MediaSourceController.cpp");
    const std::string body = bodyOf(controller, "bool MediaSourceController::writeFile");
    REQUIRE_FALSE(body.empty());

    CHECK(body.find("SourceKind::Vlc") != std::string::npos);
    CHECK(body.find("obs_data_array_create()") != std::string::npos);
    CHECK(body.find("obs_data_set_string(entry, \"value\"") != std::string::npos);
    CHECK(body.find("obs_data_set_array(settings, \"playlist\"") != std::string::npos);
    // Arrays and entries are refcounted like everything else in obs_data.
    CHECK(body.find("obs_data_array_release(arr)") != std::string::npos);
    CHECK(body.find("obs_data_release(entry)") != std::string::npos);
    // A looping VLC playlist never reaches its end, so media_ended would never
    // fire and auto-advance would be dead for VLC sources.
    CHECK(body.find("obs_data_set_bool(settings, \"loop\", false)") != std::string::npos);
    // The ffmpeg branch keeps its own settings.
    CHECK(body.find("local_file") != std::string::npos);
    CHECK(body.find("is_local_file") != std::string::npos);

    // Every write goes through that one function, so the two shapes cannot
    // drift apart again.
    CHECK(controller.find("obs_data_set_string(settings, \"local_file\"") != std::string::npos);
    size_t writes = 0;
    for (size_t i = controller.find("obs_source_update("); i != std::string::npos;
         i = controller.find("obs_source_update(", i + 1))
        ++writes;
    CHECK(writes == 1);

    // Reading the file back has to understand both shapes too, or the
    // stale-file cleanup at startup has nothing to compare against.
    const std::string current = bodyOf(controller, "std::string MediaSourceController::currentFile");
    CHECK(current.find("obs_data_get_array(settings, \"playlist\")") != std::string::npos);
}

// F-3. The vendor callbacks run on the websocket thread. GetStatus used to read
// the playlist model from there while the UI thread was mutating the same
// std::vector: a read landing inside an erase is undefined behaviour.
TEST_CASE("remote status is read from a published snapshot, not the live model") {
    const std::string main = readSource("src/plugin/plugin-main.cpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string hpp = readSource("src/plugin/PlaylistDock.hpp");

    // No direct model access from the websocket thread.
    CHECK(main.find("g_dock->itemCount()") == std::string::npos);
    CHECK(main.find("g_dock->currentIndex()") == std::string::npos);
    CHECK(main.find("g_dock->status()") != std::string::npos);

    // The snapshot is published and read under a mutex.
    CHECK(hpp.find("std::mutex snapshotMutex_") != std::string::npos);
    const std::string status = bodyOf(dock, "DeckStatus PlaylistDock::status() const");
    REQUIRE_FALSE(status.empty());
    CHECK(status.find("std::lock_guard<std::mutex>") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::snapshotStatus()").find("std::lock_guard") !=
          std::string::npos);

    // Everything that mutates still crosses to the UI thread.
    CHECK(main.find("Qt::QueuedConnection") != std::string::npos);
}

// F-4. A truncate-then-write leaves a half-written file behind if anything
// interrupts it, and truncated JSON does not parse: the whole saved playlist is
// gone. And the session was rewritten on every rebuild — once per added file,
// per probed duration, per reorder.
TEST_CASE("state is written atomically and the session write is debounced") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string store = readSource("src/plugin/SettingsStore.cpp");

    // The atomic write lives in the store now, and it is the only way in.
    CHECK(store.find("QSaveFile") != std::string::npos);
    CHECK(store.find("f.commit()") != std::string::npos);
    CHECK(bodyOf(store, "bool SettingsStore::writeAtomically").find("QIODevice::WriteOnly") !=
          std::string::npos);
    size_t truncatingOpens = 0;
    for (size_t i = store.find("QIODevice::WriteOnly"); i != std::string::npos;
         i = store.find("QIODevice::WriteOnly", i + 1))
        ++truncatingOpens;
    CHECK(truncatingOpens == 1);
    // Nothing outside the store opens a file for writing at all.
    CHECK(dock.find("QIODevice::WriteOnly") == std::string::npos);
    CHECK(bodyOf(store, "bool SettingsStore::saveSettings").find("writeAtomically") !=
          std::string::npos);
    CHECK(bodyOf(store, "bool SettingsStore::saveLibrary").find("writeAtomically") !=
          std::string::npos);
    // The user's own playlist file gets the same treatment.
    CHECK(bodyOf(dock, "bool PlaylistDock::writePlaylistTo").find("writeAtomically") !=
          std::string::npos);

    // rebuildList() schedules a save instead of performing one.
    const std::string rebuild = bodyOf(dock, "void PlaylistDock::rebuildList()");
    REQUIRE_FALSE(rebuild.empty());
    CHECK(rebuild.find("saveLibrarySoon()") != std::string::npos);
    CHECK(rebuild.find("saveLibraryNow()") == std::string::npos);
    // And a pending debounce is flushed on the way out.
    CHECK(bodyOf(dock, "void PlaylistDock::shutdown()").find("saveLibrary") != std::string::npos);

    // M-3: the schema version was written from the start but never read.
    CHECK(bodyOf(store, "LibraryData SettingsStore::loadLibrary").find("\"version\"") !=
          std::string::npos);
    // F-26: the playlist came back but the label claimed nothing was loaded.
    CHECK(bodyOf(store, "bool SettingsStore::saveLibrary").find("toLibraryJson") !=
          std::string::npos);
}

// NF-4/NF-15. The library is the deck's content, not a preference: it is always
// written and always restored, and a 1.3.x session file becomes its first
// playlist rather than being left behind.
TEST_CASE("the playlist library persists, migrates and is backed up") {
    const std::string store = readSource("src/plugin/SettingsStore.cpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");

    const std::string load = bodyOf(store, "LibraryData SettingsStore::loadLibrary");
    REQUIRE_FALSE(load.empty());
    CHECK(load.find("session.json") != std::string::npos); // the migration path
    CHECK(load.find("migrated = true") != std::string::npos);

    // Backups are rate-limited, capped, and forced at the two moments that
    // matter: the start of a session and the end of one.
    CHECK(store.find("kMaxBackups") != std::string::npos);
    CHECK(store.find("kBackupIntervalMs") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::shutdown()").find("backupLibrary(/*force=*/true)") !=
          std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::loadLibrary()").find("backupLibrary(/*force=*/true)") !=
          std::string::npos);
    // Restoring one backs up what is there first: it must not be the thing that
    // loses today's work.
    CHECK(dock.find("Status.BackupRestored") != std::string::npos);

    // Switching playlists writes the live one back first, or the edits made to
    // it since the last save would be dropped.
    const std::string switched = bodyOf(dock, "void PlaylistDock::onPlaylistSelected");
    REQUIRE_FALSE(switched.empty());
    CHECK(switched.find("commitToLibrary()") != std::string::npos);
}

// NF-5/NF-6. Both act on their own, so both are per-playlist and both say so on
// screen before anything happens.
TEST_CASE("watch folder and scheduled start are per playlist, and announced") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string library = readSource("src/core/Library.hpp");

    CHECK(library.find("watchFolder") != std::string::npos);
    CHECK(library.find("scheduledStartMs") != std::string::npos);

    // A file being copied in is not a file to add yet.
    CHECK(dock.find("kWatchDebounceMs") != std::string::npos);
    CHECK(dock.find("QFileSystemWatcher") != std::string::npos);
    // Adding the same path twice is what a watched folder would otherwise do on
    // every change.
    CHECK(bodyOf(dock, "void PlaylistDock::addPaths").find("known.count(mediapath::duplicatePathKey(p))") != std::string::npos);

    // The schedule fires once, from the pure rule, and the card counts down to
    // it: the deck acting on its own must never be a surprise.
    CHECK(dock.find("pld::shouldFireSchedule") != std::string::npos);
    CHECK(dock.find("lastScheduleFiredMs_") != std::string::npos);
    CHECK(dock.find("Card.StartingIn") != std::string::npos);
}

// NF-8. Stopping is not enough on its own: a stopped media source holds its
// last frame on air.
TEST_CASE("undo restores edits without restoring the historical playback cursor") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto body = bodyOf(dock, "void PlaylistDock::applyHistoryState");
    REQUIRE_FALSE(body.empty());
    CHECK(body.find("restoreEditedItems(") != std::string::npos);
    CHECK(body.find("playlist_.setCurrent(") == std::string::npos);
    CHECK(body.find("engine_.stop()") != std::string::npos);
}

TEST_CASE("replacing a playlist cancels old pending playback before installing new items") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    for (const char* signature : {"void PlaylistDock::activateLibraryEntry", "bool PlaylistDock::loadPlaylistFile"}) {
        const auto body = bodyOf(dock, signature);
        REQUIRE_FALSE(body.empty());
        const auto replace = body.find("playlist_.setItems(");
        REQUIRE(replace != std::string::npos);
        CHECK(body.find("engine_.cancelStage()") < replace);
        CHECK(body.find("engine_.cancelQueuedNext()") < replace);
        CHECK(body.find("stagePauseWanted_ = false") < replace);
    }
}

TEST_CASE("worker cancellation reaches media probing and update transfer") {
    const auto probe = readSource("src/plugin/MediaProbe.cpp");
    const auto scanner = readSource("src/plugin/MediaScanner.cpp");
    const auto updater = readSource("src/plugin/UpdateChecker.cpp");
    CHECK(probe.find("fmt->interrupt_callback") != std::string::npos);
    CHECK(probe.find("std::chrono::seconds(3)") != std::string::npos);
    CHECK(scanner.find("return stale(generation);") != std::string::npos);
    CHECK(updater.find("CURLOPT_XFERINFOFUNCTION") != std::string::npos);
    CHECK(updater.find("thread_->requestInterruption()") != std::string::npos);
}

TEST_CASE("queued source callbacks are invalidated by unbind") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto controller = readSource("src/plugin/MediaSourceController.cpp");
    const auto shutdown = bodyOf(dock, "void PlaylistDock::shutdown()");
    CHECK(shutdown.find("controller_.unbind()") < shutdown.find("controller_.setOnMediaEnded(nullptr)"));
    CHECK(bodyOf(controller, "void MediaSourceController::unbind()").find("++bindingGeneration_") != std::string::npos);
    CHECK(dock.find("generation == controller_.bindingGeneration()") != std::string::npos);
}

TEST_CASE("shutdown stops dock timers and ignores late callbacks") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto stop = bodyOf(dock, "void PlaylistDock::shutdown()");
    for (const char* timer : {"uiTimer_->stop()", "watchTimer_->stop()", "statusTimer_->stop()", "playbackRecordTimer_->stop()", "libraryTimer_->stop()"})
        CHECK(stop.find(timer) != std::string::npos);
    for (const char* signature : {"void PlaylistDock::onTick()", "void PlaylistDock::onScanResults", "void PlaylistDock::onMediaStarted()", "void PlaylistDock::programLayoutChanged()", "void PlaylistDock::scanWatchFolder()"})
        CHECK(bodyOf(dock, signature).find("obsShutdown_") != std::string::npos);
}

TEST_CASE("scan cache keeps only current playlist paths and empty replacements cancel scans") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    CHECK(bodyOf(dock, "void PlaylistDock::rebuildList()").find("existsCache_.swap(liveCache)") != std::string::npos);
    const auto scan = bodyOf(dock, "void PlaylistDock::onScanResults");
    CHECK(scan.find("byPath.constFind(path)") != std::string::npos);
    CHECK(scan.find("existsCache_.insert(path") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::startScan").find("scanner_->cancelPending()") != std::string::npos);
}

TEST_CASE("failed backup writes cannot prune earlier backups") {
    const auto store = readSource("src/plugin/SettingsStore.cpp");
    const auto body = bodyOf(store, "void SettingsStore::backupLibrary");
    const auto write = body.find("if (!writeAtomically");
    const auto prune = body.find("QFile::remove");
    REQUIRE(write != std::string::npos);
    REQUIRE(prune != std::string::npos);
    CHECK(write < prune);
    CHECK(body.find("return;", write) < prune);
    CHECK(body.find("lastBackupMs_ = now", write) < prune);
}

TEST_CASE("panic stops and cuts away") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string body = bodyOf(dock, "void PlaylistDock::onPanic()");
    REQUIRE_FALSE(body.empty());
    CHECK(body.find("engine_.stop()") != std::string::npos);
    CHECK(body.find("obs_frontend_set_current_scene") != std::string::npos);
    CHECK(body.find("obs_source_release(scene)") != std::string::npos);
    // Without a scene configured it still stops, and says why nothing else
    // happened rather than failing silently.
    CHECK(body.find("Status.PanicStopped") != std::string::npos);
    // It is reachable from a hotkey and from the remote API, which is where a
    // panic button is actually pressed.
    CHECK(dock.find("obs-playlist-deck.panic") != std::string::npos);
    CHECK(readSource("src/plugin/plugin-main.cpp").find("\"Panic\"") != std::string::npos);
}

// NF-13. Reading another source's playlist is generic; writing settings this
// plugin has never seen is what left VLC support inert for three releases.
TEST_CASE("importing from an OBS source reads, and never writes") {
    const std::string controller = readSource("src/plugin/MediaSourceController.cpp");
    const std::string import =
        bodyOf(controller, "std::vector<std::string> MediaSourceController::readSourcePlaylist");
    REQUIRE_FALSE(import.empty());
    CHECK(import.find("obs_source_update") == std::string::npos);
    CHECK(import.find("obs_data_set") == std::string::npos);
    CHECK(controller.find("pathsFromSettings") != std::string::npos);
    // Only the two source types whose settings are known stay bindable.
    const std::string kinds = readSource("src/core/SourceKind.cpp");
    CHECK(kinds.find("ffmpeg_source") != std::string::npos);
    CHECK(kinds.find("vlc_source") != std::string::npos);
    CHECK(kinds.find("playlist_source") == std::string::npos);
}

// F-5. rebuildList() stat()ed every path on every call — that is every add,
// remove, move, reorder, probe result and language change. On a network share
// it is a visible freeze on every click.
TEST_CASE("existence checks are cached and done off the UI thread") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string rebuild = bodyOf(dock, "void PlaylistDock::rebuildList()");
    REQUIRE_FALSE(rebuild.empty());

    CHECK(rebuild.find("QFileInfo::exists") == std::string::npos);
    CHECK(rebuild.find("existsCache_") != std::string::npos);
    // The scanner thread is where the filesystem is touched.
    const std::string scanner = readSource("src/plugin/MediaScanner.cpp");
    CHECK(scanner.find("QFileInfo::exists") != std::string::npos);
    // M-1: results arrive in batches, so a large drop does not rebuild the list
    // once per file.
    CHECK(scanner.find("batchReady") != std::string::npos);
    CHECK(scanner.find("kBatchSize") != std::string::npos);
    // A batch about a playlist that has since been replaced is discarded.
    CHECK(scanner.find("generation") != std::string::npos);
}

// F-6. "deactivate" fires only when a source is in no active scene at all, and
// in studio mode a source in preview still counts as active — so the ordinary
// program -> preview transition raised nothing and the staged clip was never
// loaded.
TEST_CASE("a staged clip is triggered by scene changes, not by deactivate") {
    const std::string main = readSource("src/plugin/plugin-main.cpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string controller = readSource("src/plugin/MediaSourceController.cpp");

    CHECK(main.find("OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED") != std::string::npos);
    CHECK(main.find("OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED") != std::string::npos);
    CHECK(main.find("OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED") != std::string::npos);
    CHECK(main.find("programLayoutChanged()") != std::string::npos);

    // Only the wiring is pinned here. The rule itself moved into the playback
    // engine and is exercised for real in test_playback_engine.cpp, against a
    // transport that can be told whether it is on air.
    CHECK(dock.find("engine_.programLayoutChanged()") != std::string::npos);
    // Which needs a real answer to "is the bound source on air".
    CHECK(controller.find("obs_frontend_get_current_scene()") != std::string::npos);
    CHECK(controller.find("sceneHasVisibleSource(obs_scene_from_source(program), source_)") != std::string::npos);
    // deactivate stays connected, as the fallback for a source removed from
    // every scene.
    CHECK(controller.find("\"deactivate\"") != std::string::npos);
}

// The extraction itself: the dock reacts to decisions, it does not make them.
// Anything below that reads as playback logic in the dock is a regression
// towards the god class this came out of.
TEST_CASE("playback decisions live in the engine, not in the dock") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string hpp = readSource("src/plugin/PlaylistDock.hpp");
    const std::string controller = readSource("src/plugin/MediaSourceController.hpp");

    // The controller is reachable from the engine through five calls, which is
    // what lets the engine be tested against a fake instead of a running OBS.
    CHECK(controller.find("public pld::IMediaTransport") != std::string::npos);
    for (const char* method : {"bool bound() const override", "bool playFile(", "bool stageFile(",
                               "void stop() override", "bool inProgram() const override"}) {
        CAPTURE(method);
        CHECK(controller.find(method) != std::string::npos);
    }

    // The state the engine owns is no longer duplicated in the dock.
    CHECK(hpp.find("pld::PlaybackEngine engine_") != std::string::npos);
    CHECK(hpp.find("EndMode mode_") == std::string::npos);
    CHECK(hpp.find("ShuffleQueue shuffle_") == std::string::npos);
    CHECK(hpp.find("pendingStageNext_") == std::string::npos);

    // And the dock no longer reimplements the decisions.
    CHECK(dock.find("pld::decideOnEnd") == std::string::npos);
    CHECK(dock.find("pld::decideOnNext") == std::string::npos);
    CHECK(dock.find("pld::decideOnPrev") == std::string::npos);
    CHECK(dock.find("applyPlayback(engine_.") != std::string::npos);
}

// F-7. The duration was read 700 ms after playIndex(), on a fixed timer with no
// idea which item it belonged to: pressing Next quickly wrote the new clip's
// duration onto the previous item.
TEST_CASE("a captured duration belongs to the item it was scheduled for") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string capture = bodyOf(dock, "void PlaylistDock::captureDuration()");
    REQUIRE_FALSE(capture.empty());

    CHECK(capture.find("playlist_.currentIndex() != captureRow_") != std::string::npos);
    CHECK(capture.find("capturePath_") != std::string::npos);
    // The trigger is the source reporting that it started, not a guessed delay.
    CHECK(dock.find("void PlaylistDock::onMediaStarted()") != std::string::npos);
    CHECK(readSource("src/plugin/MediaSourceController.cpp").find("\"media_started\"") !=
          std::string::npos);
    CHECK(dock.find("QTimer::singleShot(700") == std::string::npos);
}

// F-8. The plugin ships ten languages while about fourteen user-visible strings
// were hardcoded English, which is exactly the mix that reads as unfinished.
TEST_CASE("no user-visible string is hardcoded English") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    for (const char* literal :
         {"\"Playing: %1\"", "\"Failed to set media source.\"", "\"Loaded (paused): %1\"",
          "\"Added %1 file(s).\"", "\"Cannot open playlist file.\"", "\"Invalid JSON playlist.\"",
          "\"Cannot write playlist file.\"", "\"Saved: %1\"", "\"Opened: %1\"",
          "\"Add media files\"", "\"Save playlist\"", "\"Open playlist\""}) {
        CAPTURE(literal);
        CHECK(dock.find(literal) == std::string::npos);
    }
    // Including the file dialog titles, which are as visible as any label.
    CHECK(dock.find("T(\"Dlg.AddFiles\")") != std::string::npos);
    CHECK(dock.find("T(\"Dlg.SavePlaylist\")") != std::string::npos);
    CHECK(dock.find("T(\"Dlg.OpenPlaylist\")") != std::string::npos);
}

// F-10. Four small structs were handed to obs_hotkey_register_frontend with a
// bare `new` and never freed. They are owned now, and released only after the
// hotkeys are unregistered — while a callback could still arrive, freeing them
// would be worse than the leak.
TEST_CASE("hotkey targets are owned, and outlive their hotkeys") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    CHECK(dock.find("new HotkeyTarget{") == std::string::npos);
    CHECK(dock.find("std::make_unique<HotkeyTarget>()") != std::string::npos);
    const std::string unreg = bodyOf(dock, "void PlaylistDock::unregisterHotkeys()");
    REQUIRE_FALSE(unreg.empty());
    const auto unregisterAt = unreg.find("obs_hotkey_unregister(id)");
    const auto clearAt = unreg.find("hotkeyTargets_.clear()");
    REQUIRE(unregisterAt != std::string::npos);
    REQUIRE(clearAt != std::string::npos);
    CHECK(unregisterAt < clearAt); // order matters, and this is why
}

// P-2. Every change to the list used to mean clearing the widget and building
// every row again, throwing away the selection, the scroll position and any
// open editor with them. A model can say "this row changed".
TEST_CASE("the list is a model and a view, and scan results do not reset it") {
    const std::string model = readSource("src/plugin/PlaylistModel.cpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");

    CHECK(readSource("src/plugin/PlaylistModel.hpp").find("public QAbstractListModel") !=
          std::string::npos);
    CHECK(readSource("src/plugin/PlaylistView.hpp").find("public QListView") !=
          std::string::npos);
    // A batch of durations arriving updates rows; it does not reset the model.
    const std::string scan = bodyOf(dock, "void PlaylistDock::onScanResults");
    REQUIRE_FALSE(scan.empty());
    CHECK(scan.find("model_->updateRow") != std::string::npos);

    // Reordering and renaming are requests: the dock owns the playlist and
    // applies them through the undo history.
    CHECK(model.find("emit renameRequested") != std::string::npos);
    CHECK(model.find("emit moveRequested") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::onRowsMoved").find("recordUndo") != std::string::npos);
    // A reorder keeps playing what was playing, found by path rather than by
    // the row it used to occupy.
    const auto reorder = bodyOf(dock, "void PlaylistDock::onRowsMoved");
    CHECK(reorder.find("movedCurrent") != std::string::npos);
    CHECK(reorder.find("restCurrent") != std::string::npos);
    CHECK(reorder.find("playlist_.setCurrent(insertAt + movedCurrent)") != std::string::npos);
    CHECK(reorder.find("playlist_.setCurrent(restCurrent +") != std::string::npos);
}

// F-17. Every button carried an accessibleName and Qt::NoFocus at the same
// time: named for a screen reader, unreachable by the keyboard that drives one.
TEST_CASE("the dock is reachable from the keyboard") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string list = readSource("src/plugin/PlaylistView.cpp");

    CHECK(dock.find("setFocusPolicy(Qt::NoFocus)") == std::string::npos);
    CHECK(dock.find("setAccessibleName") != std::string::npos);
    // Return plays, Delete removes, F2 renames, Ctrl+F focuses the filter.
    CHECK(list.find("Qt::Key_Return") != std::string::npos);
    CHECK(list.find("Qt::Key_Delete") != std::string::npos);
    CHECK(list.find("Qt::Key_F2") != std::string::npos);
    CHECK(dock.find("QKeySequence::Find") != std::string::npos);
    CHECK(dock.find("QKeySequence::Undo") != std::string::npos);
}

// F-18. Icons were tinted once, from the palette in force when the dock was
// built. OBS 31 switches theme while running, and the icons stayed dark on dark.
TEST_CASE("icons follow a theme switch") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto main = readSource("src/plugin/plugin-main.cpp");
    const auto event = main.find("case OBS_FRONTEND_EVENT_THEME_CHANGED:");
    REQUIRE(event != std::string::npos);
    const auto end = main.find("break;", event);
    REQUIRE(end != std::string::npos);
    CHECK(main.substr(event, end - event).find("g_dock->themeChanged()") != std::string::npos);
    const auto changed = bodyOf(dock, "void PlaylistDock::themeChanged");
    const auto apply = bodyOf(dock, "void PlaylistDock::applyTheme");
    CHECK(changed.find("applyTheme()") != std::string::npos);
    CHECK(changed.find("floatingTitleSheet(QApplication::palette())") != std::string::npos);
    CHECK(apply.find("retintIcons()") != std::string::npos);
    CHECK(apply.find("applyPlaylistBackground()") != std::string::npos);
    CHECK(apply.find("rebuildList()") == std::string::npos);
    CHECK(apply.find("startScan(") == std::string::npos);
    // The colour tokens are derived from the palette rather than hardcoded.
    CHECK(dock.find("#e06c75") == std::string::npos);
    CHECK(readSource("src/plugin/DeckStyle.hpp").find("QPalette& pal") != std::string::npos);
}

// F-19. The 500 ms tick ran for the whole OBS session even with the dock
// closed, polling the source and repainting widgets nobody could see.
TEST_CASE("the refresh timer stops while the dock is hidden") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    CHECK(bodyOf(dock, "void PlaylistDock::hideEvent").find("uiTimer_->stop()") !=
          std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::showEvent").find("uiTimer_->start()") !=
          std::string::npos);
}

// F-23. Load names any path on the machine and the reply is rendered in the
// dock; a 500 MB "playlist" read whole would freeze OBS.
TEST_CASE("a playlist file is size-capped before it is read") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string load = bodyOf(dock, "bool PlaylistDock::loadPlaylistFile");
    REQUIRE_FALSE(load.empty());
    CHECK(load.find("kMaxPlaylistBytes") != std::string::npos);
    CHECK(load.find("Status.TooLarge") != std::string::npos);
}

// The remote API gained fields and requests without changing the two it always
// had, so existing scripts keep working.
TEST_CASE("the vendor API stays backward compatible") {
    const std::string main = readSource("src/plugin/plugin-main.cpp");
    for (const char* request : {"\"Next\"", "\"Previous\"", "\"Stop\"", "\"PlayPause\"",
                                "\"PlayIndex\"", "\"Load\"", "\"GetStatus\""}) {
        CAPTURE(request);
        CHECK(main.find(request) != std::string::npos);
    }
    // v1 response fields.
    CHECK(main.find("obs_data_set_int(resp, \"count\"") != std::string::npos);
    CHECK(main.find("obs_data_set_int(resp, \"currentIndex\"") != std::string::npos);
    // v2 additions.
    for (const char* request : {"\"GetItems\"", "\"SetMode\"", "\"Seek\"", "\"AddPaths\"",
                                "\"Clear\"", "\"SetMute\"", "\"ToggleMute\"", "\"Save\"",
                                "\"Move\"", "\"Remove\""}) {
        CAPTURE(request);
        CHECK(main.find(request) != std::string::npos);
    }
    // Events: the header has always exposed the emit call; nothing used it.
    CHECK(main.find("obs_websocket_vendor_emit_event") != std::string::npos);
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    CHECK(dock.find("\"item-started\"") != std::string::npos);
    CHECK(dock.find("\"playback-state\"") != std::string::npos);
    CHECK(dock.find("\"playlist-completed\"") != std::string::npos);

    // Issue #28. GetItems gained each item's duration without losing a field:
    // a rundown needs the length of every item, not only the one on air.
    const std::string items = bodyOf(main, "static void ws_get_items");
    REQUIRE_FALSE(items.empty());
    for (const char* field : {"\"index\"", "\"title\"", "\"path\"", "\"durationMs\""}) {
        CAPTURE(field);
        CHECK(items.find(std::string("(entry, ") + field) != std::string::npos);
    }
    const std::string status = bodyOf(main, "static void ws_get_status");
    CHECK(status.find("\"totalDurationMs\"") != std::string::npos);
    CHECK(status.find("\"unknownDurationCount\"") != std::string::npos);
}

// Issue #28. A client following the rundown re-reads GetItems when told to, so
// every edit of the item list has to say so: skipping an item on air means
// removing it, and a missed event is a rundown that no longer matches the show.
TEST_CASE("every playlist edit emits playlist-changed") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string emit = bodyOf(dock, "void PlaylistDock::emitPlaylistChanged");
    REQUIRE_FALSE(emit.empty());
    CHECK(emit.find("\"playlist-changed\"") != std::string::npos);
    for (const char* field : {"\"reason\"", "\"playlistName\"", "\"count\""}) {
        CAPTURE(field);
        CHECK(emit.find(field) != std::string::npos);
    }

    struct Site {
        const char* signature;
        const char* reason;
    };
    for (const Site& site : {
             Site{"void PlaylistDock::addPaths", "\"added\""},
             Site{"void PlaylistDock::removeRows", "\"removed\""},
             Site{"void PlaylistDock::onRowsMoved", "\"moved\""},
             Site{"void PlaylistDock::onUp", "\"moved\""},
             Site{"void PlaylistDock::onDown", "\"moved\""},
             Site{"void PlaylistDock::wsMove", "\"moved\""},
             Site{"void PlaylistDock::onItemRenamed", "\"renamed\""},
             Site{"void PlaylistDock::onClear", "\"cleared\""},
             Site{"void PlaylistDock::activateLibraryEntry", "\"switched\""},
             Site{"bool PlaylistDock::loadPlaylistFile", "\"loaded\""},
             Site{"void PlaylistDock::onUndo", "\"undo\""},
             Site{"void PlaylistDock::onRedo", "\"redo\""},
             Site{"void PlaylistDock::onFindMoved", "\"healed\""},
             Site{"void PlaylistDock::onScanResults", "\"durations-updated\""},
             Site{"void PlaylistDock::captureDuration", "\"durations-updated\""},
         }) {
        CAPTURE(site.signature);
        const std::string body = bodyOf(dock, site.signature);
        REQUIRE_FALSE(body.empty());
        CHECK(body.find(site.reason) != std::string::npos);
    }
    // Undo and redo emit from the shared helper, with the reason they pass.
    CHECK(bodyOf(dock, "void PlaylistDock::applyHistoryState")
              .find("emitPlaylistChanged(reason)") != std::string::npos);
}

// The mute belongs to the OBS source, shared with the audio mixer. The deck
// must read it and follow it, never keep a second copy: a remembered mute would
// disagree with the mixer the moment anyone touched either one, and persisting
// it in settings.json would fight OBS, which already saves it with the scene
// collection.
TEST_CASE("mute is read from the source, not remembered") {
    const std::string controller = readSource("src/plugin/MediaSourceController.cpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string store = readSource("src/plugin/SettingsStore.cpp");

    CHECK(controller.find("obs_source_muted(source_)") != std::string::npos);
    CHECK(controller.find("obs_source_set_muted(source_, muted)") != std::string::npos);
    // The source's own "mute" signal is what redraws the button, so a change
    // made in the OBS mixer shows up here too.
    CHECK(controller.find("\"mute\"") != std::string::npos);
    CHECK(dock.find("setOnMuteChanged") != std::string::npos);
    CHECK(dock.find("controller_.isMuted()") != std::string::npos);
    // No mute state is persisted by the plugin.
    CHECK(store.find("muted") == std::string::npos);

    // Auto-unmute is opt-in: a deck that silently un-mutes itself would put
    // audio on air that the operator had deliberately taken off it.
    CHECK(dock.find("settings_.unmuteOnStart && controller_.isMuted()") != std::string::npos);
    CHECK(readSource("src/plugin/SettingsStore.hpp").find("unmuteOnStart = false") !=
          std::string::npos);
}

// F-15. Four icons sat in the .qrc unused, which reads as abandoned work. They
// are used now: pencil renames, trash clears, download adds a folder.
// R66 removes the CSV menu and its unused upload icon.
TEST_CASE("no icon ships without being used") {
    const std::string qrc = readSource("resources/icons.qrc");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    REQUIRE_FALSE(qrc.empty());
    for (const char* icon : {"plus", "minus", "chevron-up", "chevron-down", "undo", "play",
                             "pause", "stop", "skip-back", "skip-forward", "save", "folder-open",
                             "pencil", "trash", "download", "refresh", "settings",
                             "search", "volume", "volume-x", "library"}) {
        CAPTURE(icon);
        const std::string file = std::string("icons/") + icon + ".svg";
        CHECK(qrc.find("<file>" + file + "</file>") != std::string::npos);
        CHECK(dock.find(":/" + file) != std::string::npos);
    }
    // Closed the other way too: the list above is the whole .qrc.
    size_t entries = 0;
    for (size_t i = qrc.find("<file>"); i != std::string::npos; i = qrc.find("<file>", i + 1))
        ++entries;
    CHECK(entries == 21);
}

// 1.4.1, order. The undo step for Up/Down was recorded after the move, so it
// held the already-moved list, and neither told the engine: a staged clip kept
// the row number it had before the move.
TEST_CASE("Up and Down record the undo step first and tell the engine") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    for (const char* signature : {"void PlaylistDock::onUp()", "void PlaylistDock::onDown()"}) {
        CAPTURE(signature);
        const std::string body = bodyOf(dock, signature);
        REQUIRE_FALSE(body.empty());
        const auto undo = body.find("recordUndo");
        const auto move = body.find("playlist_.move");
        REQUIRE(undo != std::string::npos);
        REQUIRE(move != std::string::npos);
        CHECK(undo < move);
        CHECK(body.find("engine_.playlistChanged()") != std::string::npos);
    }
    // Panic and a released source forget a staged clip instead of leaving it to
    // load later.
    CHECK(bodyOf(dock, "void PlaylistDock::onPanic()").find("engine_.stop()") !=
          std::string::npos);
    const auto stop = bodyOf(readSource("src/core/PlaybackEngine.cpp"), "void PlaybackEngine::stop()");
    REQUIRE_FALSE(stop.empty());
    CHECK(stop.find("cancelStage()") != std::string::npos);
    CHECK(stop.find("transport_.stop()") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::releaseSource()").find("engine_.cancelStage()") !=
          std::string::npos);
}

// 1.4.1, width. A long title must shorten, never set the minimum width of the
// dock, and the duration stays visible.
TEST_CASE("long titles elide instead of widening the dock") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    const std::string widgets = readSource("src/plugin/DeckWidgets.cpp");

    for (const char* label : {"nowTitle_ = nowTitle", "upNext_ = upNext", "status_ = status",
                              "loadedLabel_ = loaded", "totalsLabel_ = totals"}) {
        CAPTURE(label);
        CHECK(dock.find(label) != std::string::npos);
    }
    CHECK(dock.find("new ElidedLabel(") != std::string::npos);
    // A plain wrapping label is what made the status line move the layout.
    CHECK(dock.find("status_->setWordWrap(true)") == std::string::npos);
    // Combo boxes are sized to a fixed number of characters, not to their
    // longest entry.
    CHECK(dock.find("AdjustToMinimumContentsLengthWithIcon") != std::string::npos);
    // A list row never asks for the width of its whole title.
    const std::string size = bodyOf(dock, "QSize sizeHint(const QStyleOptionViewItem& option");
    CHECK(size.find("setWidth(0)") != std::string::npos);
    // The label reports a small minimum and a one-line fixed height.
    CHECK(widgets.find("QSizePolicy::Fixed") != std::string::npos);
    CHECK(bodyOf(widgets, "QSize ElidedLabel::minimumSizeHint").find("MMM") != std::string::npos);
}

// 1.4.1, settings. The panic scene is chosen from the scenes OBS has right now,
// not typed; and the automatic scene switch is off unless asked for.
TEST_CASE("scenes are picked from the live list, and the automatic switch is opt-in") {
    const std::string dialog = readSource("src/plugin/SettingsDialog.cpp");
    const std::string widgets = readSource("src/plugin/DeckWidgets.cpp");
    const std::string store = readSource("src/plugin/SettingsStore.hpp");
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");

    CHECK(dialog.find("panicScene_ = new QLineEdit") == std::string::npos);
    CHECK(dialog.find("autoSwitchScene_ = new QLineEdit") == std::string::npos);
    CHECK(dialog.find("panicScene_ = new SceneComboBox") != std::string::npos);
    CHECK(widgets.find("obs_frontend_get_scenes") != std::string::npos);
    // Read again each time the list is opened.
    CHECK(bodyOf(widgets, "void SceneComboBox::showPopup").find("populate(") != std::string::npos);
    CHECK(store.find("bool autoSwitchEnabled = false;") != std::string::npos);

    const std::string run = bodyOf(dock, "void PlaylistDock::runAutoSwitch()");
    REQUIRE_FALSE(run.empty());
    CHECK(run.find("shouldAutoSwitch") != std::string::npos);
    CHECK(run.find("obs_frontend_set_current_transition") != std::string::npos);
    CHECK(run.find("obs_frontend_preview_program_trigger_transition") != std::string::npos);
    // It is the end of a real item that triggers it, not any media_ended.
    const std::string ended = bodyOf(dock, "void PlaylistDock::onMediaEnded()");
    CHECK(ended.find("PlaybackOutcome::Nothing") != std::string::npos);
    CHECK(ended.find("runAutoSwitch()") != std::string::npos);
    // The operator's own transition is put back.
    CHECK(dock.find("transitionToRestore_") != std::string::npos);
    CHECK(readSource("src/plugin/plugin-main.cpp").find("transitionStopped()") !=
          std::string::npos);
}

// 1.4.2: the version label spilled out of the dock once an update was announced.
// A QLabel's minimum width is that of its whole text, and the label carried
// "vX - update to vY" as rich text, so it could not be narrower than that.
TEST_CASE("the version is a fixed label and the update link elides on its own") {
    const std::string dock = readSource("src/plugin/PlaylistDock.cpp");
    REQUIRE_FALSE(dock.empty());

    const std::string build = bodyOf(dock, "void PlaylistDock::buildUi()");
    REQUIRE_FALSE(build.empty());
    // The version never changes width...
    CHECK(build.find("versionLabel_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed)") !=
          std::string::npos);
    // ...and the link is a separate label that shortens.
    CHECK(build.find("auto* updateLink = new ElidedLabel()") != std::string::npos);
    CHECK(build.find("opsRow->insertWidget(8, updateLink_)") != std::string::npos);

    // The announcement no longer touches the version label.
    const std::string result = bodyOf(dock, "void PlaylistDock::onUpdateResult");
    REQUIRE_FALSE(result.empty());
    CHECK(result.find("versionLabel_") == std::string::npos);
    CHECK(result.find("updateLink_->setText(") != std::string::npos);
}

// Start-only MKV chapter ranges must work without a slower probe or decoding.
TEST_CASE("chapter timing fills absent ends and rejects unsafe ranges") {
    using pld::resolveChapterEndMs;
    using std::nullopt;
    CHECK(resolveChapterEndMs(0, nullopt, 2000, 6000, 0).value_or(-1) == 2000);
    CHECK(resolveChapterEndMs(2000, nullopt, 4000, 6000, 2000).value_or(-1) == 4000);
    CHECK(resolveChapterEndMs(4000, nullopt, nullopt, 6000, 4000).value_or(-1) == 6000);
    CHECK(resolveChapterEndMs(0, 1500, 2000, 6000, 0).value_or(-1) == 1500);
    CHECK(resolveChapterEndMs(2000.125L, nullopt, 4000.25L, 6000, 1500).value_or(-1) == 4000.25L);
    CHECK_FALSE(resolveChapterEndMs(2000, 1000, 4000, 6000, 0).has_value());
    CHECK_FALSE(resolveChapterEndMs(2000, 5000, 4000, 6000, 0).has_value());
    CHECK_FALSE(resolveChapterEndMs(4000, nullopt, 2000, 6000, 0).has_value());
    CHECK_FALSE(resolveChapterEndMs(2000, nullopt, 2000, 6000, 0).has_value());
    CHECK_FALSE(resolveChapterEndMs(2000, nullopt, 4000, 6000, 2500).has_value());
    CHECK_FALSE(resolveChapterEndMs(6000, nullopt, nullopt, 6000, 0).has_value());
    CHECK_FALSE(resolveChapterEndMs(4000, 6002, nullopt, 6000, 0).has_value());
}

TEST_CASE("scene resume only resumes a Deck-owned pause on the same file") {
    using Action = pld::SceneResumeAction;
    pld::SceneResume state;
    CHECK(state.observe(true, 1, "a", true, true, false) == Action::None);
    CHECK(state.observe(true, 1, "a", false, true, false) == Action::Pause);
    CHECK(state.observe(true, 1, "a", false, false, true) == Action::None);
    CHECK(state.observe(true, 1, "a", true, false, true) == Action::Resume);
    CHECK(state.observe(true, 1, "a", true, true, false) == Action::None);
    CHECK(state.observe(true, 1, "a", false, false, true) == Action::None);
    CHECK(state.observe(true, 1, "a", true, false, true) == Action::None);
    CHECK(state.observe(true, 1, "a", false, true, false) == Action::Pause);
    state.cancelHold();
    CHECK(state.observe(true, 1, "a", true, false, true) == Action::None);
    CHECK(state.observe(true, 1, "a", false, true, false) == Action::Pause);
    CHECK(state.observe(true, 1, "b", true, false, true) == Action::None);
    CHECK(state.observe(true, 1, "b", false, true, false) == Action::Pause);
    CHECK(state.observe(true, 2, "b", true, false, true) == Action::None);
    CHECK(state.observe(true, 2, "b", false, true, false) == Action::Pause);
    CHECK(state.observe(false, 2, "b", false, false, true) == Action::None);
    CHECK(state.observe(true, 2, "b", true, false, true) == Action::None);
    CHECK(state.observe(true, 2, "b", false, true, false) == Action::Pause);
    CHECK(state.observe(true, 2, "b", true, false, false) == Action::None);
}
TEST_CASE("chapter keep rules preserve only selected OP and ED chapters") {
    const auto rules = pld::parseChapterKeepRules("series|op; episode 12.mkv | ed ; other|op,ed; |op;bad|xyz;bad|op,");
    REQUIRE(rules.size() == 3);
    CHECK(pld::keepChapter(rules, "/series/episode 1.mkv", "op"));
    CHECK_FALSE(pld::keepChapter(rules, "/series/episode 1.mkv", "ed"));
    CHECK(pld::keepChapter(rules, "/series/episode 12.mkv", "ending"));
    CHECK(pld::keepChapter(rules, "/other/episode.mkv", "opening"));
    CHECK(pld::keepChapter(rules, "/series/episode 1.mkv", "intro"));
    CHECK(pld::keepChapter(rules, "/other/episode.mkv", "intro 2"));
    CHECK_FALSE(pld::keepChapter(rules, "/series/episode 1.mkv", "outro"));
    CHECK(pld::keepChapter(rules, "/series/episode 12.mkv", "outro"));
    CHECK_FALSE(pld::keepChapter(rules, "/unmatched/file.mkv", "intro"));
    CHECK_FALSE(pld::keepChapter(rules, "/other/episode.mkv", "introduction"));
    CHECK_FALSE(pld::keepChapter(rules, "/other/episode.mkv", "outro preview"));
    CHECK_FALSE(pld::keepChapter(pld::parseChapterKeepRules(""), "/series/episode.mkv", "intro"));
    CHECK(pld::keepChapter(rules, "/other/episode.mkv", "op 2"));
    CHECK(pld::keepChapter(rules, "/other/episode.mkv", "ed1"));
    CHECK(pld::keepChapter(rules, "/other/episode.mkv", "エンディング"));
    CHECK_FALSE(pld::keepChapter(rules, "/unmatched/file.mkv", "op"));
    CHECK_FALSE(pld::keepChapter(rules, "/other/episode.mkv", "part a"));
    CHECK_FALSE(pld::keepChapter(rules, "/other/episode.mkv", "operation"));
    CHECK_FALSE(pld::keepChapter(pld::parseChapterKeepRules(""), "/series/episode.mkv", "op"));
}

TEST_CASE("stream status position preserves the old default and is editable from both menus") {
    const auto store = readSource("src/plugin/SettingsStore.cpp");
    const auto config = readSource("src/plugin/SettingsStore.hpp");
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto dialog = readSource("src/plugin/SettingsDialog.cpp");
    CHECK(config.find("bool streamStatusByProfile = false") != std::string::npos);
    CHECK(store.find("o.value(\"streamStatusByProfile\").toBool(false)") != std::string::npos);
    CHECK(store.find("o[\"streamStatusByProfile\"] = settings.streamStatusByProfile") != std::string::npos);
    CHECK(dialog.find("streamStatusPosition_->addItem(T(\"Settings.StreamStatusRight\"), false)") != std::string::npos);
    CHECK(dialog.find("streamStatusPosition_->addItem(T(\"Settings.StreamStatusByProfile\"), true)") != std::string::npos);
    CHECK(dialog.find("out.streamStatusByProfile = streamStatusPosition_->currentData().toBool()") != std::string::npos);
    const auto setup = bodyOf(dock, "void PlaylistDock::setupFloatingAppearance()");
    CHECK(setup.find("applyStreamStatusPlacement()") != std::string::npos);
    const auto placement = bodyOf(dock, "void PlaylistDock::applyStreamStatusPlacement()");
    REQUIRE_FALSE(placement.empty());
    CHECK(placement.find("setAdjacentStatus(adjacent)") != std::string::npos);
    CHECK(placement.find("setStretchFactor(streamProfile_.data(), adjacent ? 0 : 1)") != std::string::npos);
    CHECK(placement.find("setStretchFactor(streamStatusSpacer_.data(), adjacent ? 1 : 0)") != std::string::npos);
    CHECK(placement.find("streamStatusSpacer_->setVisible(adjacent)") != std::string::npos);
    CHECK(placement.find("controller_") == std::string::npos);
    CHECK(placement.find("engine_") == std::string::npos);
    CHECK(dock.find("settings_.streamStatusByProfile = adjacent;") != std::string::npos);
    CHECK(dock.find("addStatusPosition(T(\"Settings.StreamStatusRight\"), false)") != std::string::npos);
    CHECK(dock.find("addStatusPosition(T(\"Settings.StreamStatusByProfile\"), true)") != std::string::npos);
    const auto settings = bodyOf(dock, "void PlaylistDock::onOpenSettings()");
    CHECK(settings.find("if (statusPositionChanged) applyStreamStatusPlacement();") != std::string::npos);
}

TEST_CASE("R100 title alignment uses one gap and playing band follows the theme") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto setup = bodyOf(dock, "void PlaylistDock::setupFloatingAppearance()");
    const auto placement = bodyOf(dock, "void PlaylistDock::applyStreamStatusPlacement()");
    CHECK(dock.find("constexpr int kTitleProfileGap = 5;") != std::string::npos);
    CHECK(setup.find("row->addSpacing(qMax(0, kTitleProfileGap - row->spacing()))") != std::string::npos);
    CHECK(placement.find("gap->changeSize(qMax(0, kTitleProfileGap - row->spacing())") != std::string::npos);
    CHECK(placement.find("adjacent ? 6 : 0") != std::string::npos);
    const auto band = bodyOf(dock, "void PlaylistDock::updateNowPlayingTitle()");
    CHECK(band.find("lightPlaybackTheme()") != std::string::npos);
    CHECK(band.find("#363C46") != std::string::npos);
    CHECK(band.find("#DCE3E8") != std::string::npos);
    CHECK(band.find("background:transparent") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::themeChanged()").find("updateNowPlayingTitle();") != std::string::npos);
}

TEST_CASE("R104 current row and playback band share vivid theme-aware ink and stable geometry") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto theme = bodyOf(dock, "bool lightPlaybackTheme()");
    CHECK(theme.find("floatingTitleBackground(QApplication::palette()).lightness() >= 128") != std::string::npos);
    const auto ink = bodyOf(dock, "QColor playbackInk()");
    CHECK(ink.find("lightPlaybackTheme() ? QColor(\"#005BE6\") : QColor(\"#78B8FF\")") != std::string::npos);
    const auto state = bodyOf(dock, "class NowPlayingStateLabel");
    CHECK(state.find("p.setBrush(playbackInk())") != std::string::npos);
    CHECK(state.find("p.setPen(playbackInk())") != std::string::npos);
    const auto title = bodyOf(dock, "class NowPlayingLabel");
    CHECK(title.find("p.setPen(playbackInk())") != std::string::npos);
    const auto row = bodyOf(dock, "class ItemDelegate");
    CHECK(row.find("if (current) ink = playbackInk();") != std::string::npos);
    CHECK(row.find("if (selected)\n            painter->fillRect(opt.rect, QColor(0, 0, 0, 45));") != std::string::npos);
    CHECK(row.find("normal.setWeight(QFont::Normal);") != std::string::npos);
    CHECK(row.find("emphasis.setWeight(QFont::DemiBold);") != std::string::npos);
    CHECK(row.find("const QFont& digits = current ? emphasis : normal;") != std::string::npos);
    CHECK(row.find("qMax(normalMetrics.horizontalAdvance(text) * normalScale,") != std::string::npos);
    CHECK(row.find("emphasisMetrics.horizontalAdvance(text) * emphasisScale)") != std::string::npos);
    CHECK(row.find("const qreal numW = (places * digitWidth + columnAdvance(QStringLiteral(\".\")) + 1) / scale;") != std::string::npos);
    CHECK(row.find("columnAdvance(duration)) + 3) / scale") != std::string::npos);
    CHECK(row.find("numRect.right() + 4 / scale") != std::string::npos);
    CHECK(row.find("std::max(22, QFontMetrics(rowFont).height() + 3)") != std::string::npos);
    CHECK(state.find("nowPlayingLineHeight(fontMetrics())") != std::string::npos);
    CHECK(title.find("nowPlayingLineHeight(fontMetrics())") != std::string::npos);
    CHECK(state.find("nowPlayingBaseline(r, metrics)") != std::string::npos);
    CHECK(title.find("nowPlayingBaseline(r, metrics)") != std::string::npos);
    CHECK(state.find("metrics.tightBoundingRect(text())") != std::string::npos);
    CHECK(state.find("p.drawText(r.left() + 16, baseline, text())") != std::string::npos);
    const auto line = bodyOf(dock, "int nowPlayingLineHeight(");
    CHECK(line.find("qMax(11, qMax(metrics.lineSpacing(), metrics.height() + 2))") != std::string::npos);
    const auto ui = bodyOf(dock, "void PlaylistDock::buildUi()");
    CHECK(ui.find("titleFont.setPointSizeF(titleFont.pointSizeF() + 1.0)") != std::string::npos);
    CHECK(ui.find("titleFont.setPixelSize(titleFont.pixelSize() + 1)") != std::string::npos);
    CHECK(ui.find("nowTitle_->setFont(titleFont)") != std::string::npos);
    CHECK(ui.find("nowState_->setFont(titleFont)") != std::string::npos);
    CHECK(ui.find("titleRow->setContentsMargins(2, 0, 2, 0)") != std::string::npos);
    CHECK(ui.find("cardCol->setContentsMargins(4, 2, 4, 1)") != std::string::npos);
    CHECK(ui.find("cardCol->addSpacing(2)") != std::string::npos);
    CHECK(ui.find("new LeftShiftHBoxLayout(6)") != std::string::npos);
    CHECK(ui.find("volume_->setFixedHeight(24)") != std::string::npos);
    CHECK(ui.find("opsRow->setContentsMargins(1, 0, 7, 0)") != std::string::npos);
    CHECK(row.find("if (missing) ink = pld::style::warning(pal);") != std::string::npos);
    CHECK(row.find("range.format.setForeground(pld::style::accent(pal))") != std::string::npos);
    const auto band = bodyOf(dock, "void PlaylistDock::updateNowPlayingTitle()");
    CHECK(band.find("lightPlaybackTheme()") != std::string::npos);
    CHECK(band.find("#DCE3E8") != std::string::npos);
    CHECK(band.find("#363C46") != std::string::npos);
    CHECK(band.find("background:transparent") != std::string::npos);
}

TEST_CASE("R100 normal-use features are enabled by default without forcing saved values") {
    const auto config = readSource("src/plugin/SettingsStore.hpp");
    const auto store = readSource("src/plugin/SettingsStore.cpp");
    for (const std::string key : {"sceneResume", "chapterMarkersEnabled", "chapterAutoSkip"}) {
        CHECK(config.find("bool " + key + " = true;") != std::string::npos);
        CHECK(store.find("o.value(\"" + key + "\").toBool(out." + key + ")") != std::string::npos);
        CHECK(store.find("o[\"" + key + "\"] = settings." + key) != std::string::npos);
    }
    CHECK(config.find("bool chapterPartialMatch = false;") != std::string::npos);
    CHECK(config.find("gomi,料理人,なぎら,op,ed,ending,intro") != std::string::npos);
    CHECK(store.find("o.value(\"chapterSkipWords\").toString(out.chapterSkipWords)") != std::string::npos);
    CHECK(config.find("bool seekPreviewEnabled = false;") != std::string::npos);
    CHECK(config.find("QString chapterKeepRules;") != std::string::npos);
}

TEST_CASE("floating caption controls are centred and opacity is in the playlist context menu") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto setup = bodyOf(dock, "void PlaylistDock::setupFloatingAppearance()");
    const auto menu = bodyOf(dock, "void PlaylistDock::onContextMenu(const QPoint& pos)");
    CHECK(setup.find("FloatingCaptionButton::Glyph::Minimize") != std::string::npos);
    CHECK(setup.find("FloatingCaptionButton::Glyph::Close") != std::string::npos);
    CHECK(setup.find("row->addWidget(minimize, 0, Qt::AlignVCenter)") != std::string::npos);
    CHECK(setup.find("row->addWidget(close, 0, Qt::AlignVCenter)") != std::string::npos);
    CHECK(setup.find("title->setContentsMargins(0, 0, 0, 2)") != std::string::npos);
    CHECK(setup.find("new QSlider(Qt::Horizontal, bar)") == std::string::npos);
    CHECK(setup.find("new StreamStatusDot(indicator)") != std::string::npos);
    CHECK(dock.find("setFixedSize(28, 28)") != std::string::npos);
    CHECK(dock.find("const QPointF centre = QRectF(rect()).center()") != std::string::npos);
    CHECK(dock.find("constexpr qreal half = 5.5") != std::string::npos);
    CHECK(dock.find("QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap)") != std::string::npos);
    CHECK(dock.find("metrics.tightBoundingRect(reference_->text())") != std::string::npos);
    const auto status = bodyOf(dock, "void PlaylistDock::refreshStreamStatus(bool tick)");
    CHECK(status.find("state == 1 ? (dark ? QStringLiteral(\"#49E781\") : QStringLiteral(\"#009B3A\"))") != std::string::npos);
    CHECK(status.find("state == 3 ? (dark ? QStringLiteral(\"#ef4444\") : QStringLiteral(\"#b42318\"))") != std::string::npos);
    CHECK(status.find("state == 2 ? (dark ? QStringLiteral(\"#eab308\") : QStringLiteral(\"#805600\"))") != std::string::npos);
    CHECK(menu.find("menu.addAction(T(\"Settings.PlaylistOpacity\"))") != std::string::npos);
    CHECK(menu.find("new QWidgetAction(opacityMenu)") == std::string::npos);
    CHECK(menu.find("menu.exec(list_->viewport()->mapToGlobal(pos))") < menu.rfind("QDialog dialog(this)"));
    CHECK(menu.find("if (chosen != opacityAction || obsShutdown_) return;") != std::string::npos);
    CHECK(menu.find("new QSlider(Qt::Horizontal, &dialog)") != std::string::npos);
    CHECK(menu.find("slider->setMinimumHeight(24)") != std::string::npos);
    CHECK(menu.find("connect(slider, &QSlider::valueChanged, &dialog") != std::string::npos);
    CHECK(menu.rfind("dialog.exec();") < menu.rfind("saveSettings();"));
    CHECK(menu.find("QDialogButtonBox::Close") != std::string::npos);
    CHECK(menu.find("slider->setRange(30, 100)") != std::string::npos);
    CHECK(menu.find("slider->setSingleStep(1)") != std::string::npos);
    CHECK(menu.find("opacitySliderSheet(QApplication::palette())") != std::string::npos);
    CHECK(bodyOf(dock, "QString opacitySliderSheet(const QPalette& pal)").find("#569cff") != std::string::npos);
    CHECK(menu.find("slider->setValue(savedOpacity)") != std::string::npos);
    CHECK(menu.find("settings_.floatingOpacity = value") != std::string::npos);
    CHECK(menu.find("applyPlaylistBackground()") != std::string::npos);
    CHECK(menu.find("const int savedOpacity = settings_.floatingOpacity") != std::string::npos);
    CHECK(menu.find("if (!obsShutdown_ && savedOpacity != settings_.floatingOpacity) saveSettings();") != std::string::npos);
    CHECK(menu.find("saveSettings()") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::applyPlaylistBackground()").find("root->setListBackground(viewport, settings_.floatingOpacity, floating)") != std::string::npos);
}

TEST_CASE("floating Deck independence is window-local and minimizing is not closing") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto independent = bodyOf(dock, "bool configureIndependentDeckWindow(QDockWidget* dock)");
    CHECK(independent.find("!dock->isFloating() || !dock->isWindow()") != std::string::npos);
    CHECK(independent.find("pid != GetCurrentProcessId()") != std::string::npos);
    CHECK(independent.find("WS_CHILD") != std::string::npos);
    CHECK(independent.find("window->setTransientParent(nullptr)") != std::string::npos);
    CHECK(independent.find("SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, 0)") != std::string::npos);
    CHECK(independent.find("(originalEx | WS_EX_APPWINDOW) & ~LONG_PTR(WS_EX_TOOLWINDOW)") != std::string::npos);
    CHECK(independent.find("SWP_NOACTIVATE") != std::string::npos);
    CHECK(independent.find("SetWindowLongPtrW(hwnd, GWL_EXSTYLE, originalEx)") != std::string::npos);
    CHECK(independent.find("dock->setAttribute(Qt::WA_QuitOnClose, false)") != std::string::npos);
    CHECK(independent.find("setParent(") == std::string::npos);
    const auto setup = bodyOf(dock, "void PlaylistDock::setupFloatingAppearance()");
    CHECK(setup.find("syncIndependentFloatingWindow())") != std::string::npos);
    CHECK(setup.find("dock->showMinimized()") != std::string::npos);
    CHECK(setup.find("connect(close, &QPushButton::clicked, dock, &QWidget::close)") != std::string::npos);
    CHECK(setup.find("dock->setTitleBarWidget(original.data())") != std::string::npos);
    const auto hide = bodyOf(dock, "void PlaylistDock::hideEvent(QHideEvent* event)");
    CHECK(hide.find("!settings_.chapterAutoSkip && !floatingDeckMinimized()") != std::string::npos);
    const auto tick = bodyOf(dock, "void PlaylistDock::onTick()");
    CHECK(tick.find("seekPreview_->takeAutoSkip") < tick.find("if (!isVisible())"));
    CHECK(tick.find("if (floatingDeckMinimized()) checkSchedule()") != std::string::npos);
    CHECK(bodyOf(dock, "void PlaylistDock::shutdown()").find("uiTimer_->stop()") != std::string::npos);
    CHECK(bodyOf(dock, "bool PlaylistDock::eventFilter(QObject* watched, QEvent* event)").find("QEvent::WinIdChange") != std::string::npos);
}

TEST_CASE("Program membership follows visibility through groups and nested scenes") {
    const auto controller = readSource("src/plugin/MediaSourceController.cpp");
    const auto traversal = bodyOf(controller, "bool sceneHasVisibleSource");
    const auto program = bodyOf(controller, "bool MediaSourceController::isInProgram");
    REQUIRE_FALSE(traversal.empty());
    REQUIRE_FALSE(program.empty());
    const auto visibility = traversal.find("if (!obs_sceneitem_visible(item)) return true;");
    REQUIRE(visibility != std::string::npos);
    CHECK(visibility < traversal.find("obs_sceneitem_get_source(item)"));
    CHECK(traversal.find("child == state.target") != std::string::npos);
    CHECK(traversal.find("obs_sceneitem_group_get_scene(item)") != std::string::npos);
    CHECK(traversal.find("obs_scene_from_source(child)") != std::string::npos);
    CHECK(traversal.find("sceneHasVisibleSource(nested, state.target)") != std::string::npos);
    CHECK(program.find("sceneHasVisibleSource(obs_scene_from_source(program), source_)") != std::string::npos);
    CHECK(program.find("obs_scene_find_source_recursive") == std::string::npos);
}

// Folder drops use the same recursive natural-order scan as Add Folder.
// Both list and append-only drop surfaces route to the same insertion path.
TEST_CASE("external folder drops expand only at insertion and preserve folder batches") {
    const auto dock = readSource("src/plugin/PlaylistDock.cpp");
    const auto view = readSource("src/plugin/PlaylistView.cpp");
    const auto filter = bodyOf(dock, "bool PlaylistDock::eventFilter");
    const auto drop = bodyOf(dock, "void PlaylistDock::onFilesDropped");
    const auto scan = bodyOf(dock, "QStringList mediaFilesIn");
    const auto append = bodyOf(dock, "void PlaylistDock::addPaths");
    REQUIRE_FALSE(filter.empty());
    REQUIRE_FALSE(drop.empty());
    REQUIRE_FALSE(scan.empty());
    REQUIRE_FALSE(append.empty());
    CHECK(filter.find("QFileInfo(path).isDir()") != std::string::npos);
    CHECK(filter.find("onFilesDropped(paths, playlist_.size())") != std::string::npos);
    CHECK(filter.find("mediaFilesIn(") == std::string::npos);
    CHECK(view.find("emit filesDropped(paths, row)") != std::string::npos);
    CHECK(drop.find("std::stable_sort(ordered.begin(), ordered.end()") != std::string::npos);
    CHECK(drop.find("QFileInfo(path).isDir()") != std::string::npos);
    CHECK(drop.find("expanded.append(mediaFilesIn(path, /*recursive=*/true))") != std::string::npos);
    CHECK(drop.find("expanded.append(path)") != std::string::npos);
    CHECK(drop.find("addPaths(expanded, true, destination)") != std::string::npos);
    CHECK(scan.find("QDirIterator::Subdirectories") != std::string::npos);
    CHECK(scan.find("QDirIterator::FollowSymlinks") == std::string::npos);
    CHECK(scan.find("mediapath::isMediaFile") != std::string::npos);
    CHECK(scan.find("mediapath::naturalLess") != std::string::npos);
    CHECK(append.find("settings_.preventDuplicateAdds") != std::string::npos);
    CHECK(append.find("recordUndo(") != std::string::npos);
}
