// SPDX-License-Identifier: GPL-2.0-or-later
#include "SettingsStore.hpp"
#include "PlaylistIO.hpp"

#include <obs-module.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>

namespace {
// Resolves a file inside the plugin's own OBS config folder, creating the
// folder if this is the first run.
QString configPath(const char* name) {
    char* p = obs_module_config_path(name);
    QString s = p ? QString::fromUtf8(p) : QString();
    bfree(p);
    if (!s.isEmpty()) QDir().mkpath(QFileInfo(s).absolutePath());
    return s;
}

// How many copies of the library to keep, and how often to take one. Twenty
// backups of the same minute are worth nothing; twenty spread over a show are
// worth a great deal.
constexpr int kMaxBackups = 20;
constexpr qint64 kBackupIntervalMs = 10 * 60 * 1000;
} // namespace

bool SettingsStore::writeAtomically(const QString& path, const QByteArray& bytes) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return false;
    }
    return f.commit();
}

QJsonObject SettingsStore::loadPlaybackRecord() const {
    QFile f(configPath("last-playback.json"));
    if (!f.open(QIODevice::ReadOnly) || f.size() > 32768) return {};
    const auto doc = QJsonDocument::fromJson(f.read(32768));
    return doc.isObject() ? doc.object() : QJsonObject{};
}
bool SettingsStore::savePlaybackRecord(const QJsonObject& record) const {
    const QString path = configPath("last-playback.json");
    const QByteArray bytes = QJsonDocument(record).toJson(QJsonDocument::Compact);
    return !path.isEmpty() && bytes.size() <= 32768 && writeAtomically(path, bytes);
}
QString SettingsStore::settingsPath() const { return configPath("settings.json"); }
QString SettingsStore::libraryPath() const { return configPath("library.json"); }

QString SettingsStore::backupDir() const {
    const QString marker = configPath("backups/.keep");
    if (marker.isEmpty()) return {};
    return QFileInfo(marker).absolutePath();
}

DeckSettings SettingsStore::loadSettings() const {
    DeckSettings out;
    QFile f(settingsPath());
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return out;
    const QJsonObject o = doc.object();
    out.mode = pld::endModeFromInt(o.value("mode").toInt(0));
    out.source = o.value("source").toString();
    out.enableProbe = o.value("enableProbe").toBool(true);
    out.preventDuplicateAdds = o.value("preventDuplicateAdds").toBool(true);
    out.relativePaths = o.value("relativePaths").toBool(false);
    out.unmuteOnStart = o.value("unmuteOnStart").toBool(false);
    out.sceneResume = o.value("sceneResume").toBool(out.sceneResume);
    out.panicScene = o.value("panicScene").toString();
    out.autoSwitchEnabled = o.value("autoSwitchEnabled").toBool(false);
    out.autoSwitchScene = o.value("autoSwitchScene").toString();
    out.autoSwitchEffect = pld::switchEffectFromInt(o.value("autoSwitchEffect").toInt(0));
    out.language = o.value("language").toString("auto");
    out.playlistFont = o.value("playlistFont").toString("Segoe UI Symbol").trimmed();
    if (out.playlistFont.isEmpty()) out.playlistFont = QStringLiteral("Segoe UI Symbol");
    out.playlistFontSize = qBound(8, o.value("playlistFontSize").toInt(10), 24);
    out.floatingOpacity = qBound(30, o.value("floatingOpacity").toInt(100), 100);
    out.streamStatusByProfile = o.value("streamStatusByProfile").toBool(false);
    out.settingsTab = qBound(0, o.value("settingsTab").toInt(0), 3);
    out.chapterMarkersEnabled = o.value("chapterMarkersEnabled").toBool(out.chapterMarkersEnabled);
    out.chapterAutoSkip = o.value("chapterAutoSkip").toBool(out.chapterAutoSkip);
    out.chapterPartialMatch = o.value("chapterPartialMatch").toBool(false);
    out.chapterSkipWords = o.value("chapterSkipWords").toString(out.chapterSkipWords).left(1024);
    out.chapterKeepRules = o.value("chapterKeepRules").toString().left(8192);
    out.workShuffle = o.value("workShuffle").toBool(false);
    out.workGrouped = o.value("workGrouped").toBool(false);
    out.workColorsEnabled = o.value("workColorsEnabled").toBool(false);
    out.workCurrentOwnColor = o.value("workCurrentOwnColor").toBool(true);
    out.workShowOrder = o.value("workShowOrder").toBool(false);
    out.workMarkPlayed = o.value("workMarkPlayed").toBool(false);
    out.workOrders = o.value("workOrders").toObject();
    for (const auto& value : o.value("foldedWorks").toArray()) if (value.isString()) out.foldedWorks.append(value.toString());
    out.workColors = o.value("workColors").toObject();
    out.seekPreviewEnabled = o.value("seekPreviewEnabled").toBool(false);
    const int previewWidth = o.value("seekPreviewWidth").toInt(320);
    out.seekPreviewWidth = (previewWidth == 240 || previewWidth == 400) ? previewWidth : 320;
    const int previewDelay = o.value("seekPreviewDelayMs").toInt(300);
    out.seekPreviewDelayMs = (previewDelay == 100 || previewDelay == 200 || previewDelay == 300 || previewDelay == 500 || previewDelay == 800 || previewDelay == 1000 || previewDelay == 1500 || previewDelay == 2000) ? previewDelay : 300;
    out.lastDir = o.value("lastDir").toString();
    return out;
}

bool SettingsStore::saveSettings(const DeckSettings& settings) const {
    const QString path = settingsPath();
    if (path.isEmpty()) return false;
    QJsonObject o;
    o["mode"] = static_cast<int>(settings.mode);
    // The remembered choice, never the combo's current text: that reads as the
    // "no source configured" placeholder whenever the active scene collection
    // does not contain the chosen source.
    o["source"] = settings.source;
    o["enableProbe"] = settings.enableProbe;
    o["preventDuplicateAdds"] = settings.preventDuplicateAdds;
    o["relativePaths"] = settings.relativePaths;
    o["unmuteOnStart"] = settings.unmuteOnStart;
    o["sceneResume"] = settings.sceneResume;
    o["panicScene"] = settings.panicScene;
    o["autoSwitchEnabled"] = settings.autoSwitchEnabled;
    o["autoSwitchScene"] = settings.autoSwitchScene;
    o["autoSwitchEffect"] = static_cast<int>(settings.autoSwitchEffect);
    o["language"] = settings.language;
    o["playlistFont"] = settings.playlistFont;
    o["playlistFontSize"] = settings.playlistFontSize;
    o["floatingOpacity"] = qBound(30, settings.floatingOpacity, 100);
    o["streamStatusByProfile"] = settings.streamStatusByProfile;
    o["settingsTab"] = qBound(0, settings.settingsTab, 3);
    o["chapterMarkersEnabled"] = settings.chapterMarkersEnabled;
    o["chapterAutoSkip"] = settings.chapterAutoSkip;
    o["chapterPartialMatch"] = settings.chapterPartialMatch;
    o["chapterSkipWords"] = settings.chapterSkipWords.left(1024);
    o["chapterKeepRules"] = settings.chapterKeepRules.left(8192);
    o["workShuffle"] = settings.workShuffle;
    o["workGrouped"] = settings.workGrouped;
    o["workColorsEnabled"] = settings.workColorsEnabled;
    o["workCurrentOwnColor"] = settings.workCurrentOwnColor;
    o["workShowOrder"] = settings.workShowOrder;
    o["workMarkPlayed"] = settings.workMarkPlayed;
    o["workOrders"] = settings.workOrders;
    o["foldedWorks"] = QJsonArray::fromStringList(settings.foldedWorks);
    o["workColors"] = settings.workColors;
    o["seekPreviewEnabled"] = settings.seekPreviewEnabled;
    o["seekPreviewWidth"] = settings.seekPreviewWidth;
    o["seekPreviewDelayMs"] = settings.seekPreviewDelayMs;
    o["lastDir"] = settings.lastDir;
    return writeAtomically(path, QJsonDocument(o).toJson(QJsonDocument::Compact));
}

bool SettingsStore::saveLibrary(const std::vector<pld::PlaylistEntry>& entries, int active) {
    const QString path = libraryPath();
    if (path.isEmpty()) return false;
    return writeAtomically(path,
                           QByteArray::fromStdString(pld::io::toLibraryJson(entries, active)));
}

LibraryData SettingsStore::loadLibrary() const {
    LibraryData out;
    const QString path = libraryPath();

    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray raw = f.readAll();
        f.close();
        // The schema version is read, not just written: a file from a future
        // version is kept aside rather than half-understood.
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject() && doc.object().value("version").toInt(1) > 2) {
            QFile::remove(path + ".bak");
            QFile::rename(path, path + ".bak");
            out.fromNewerVersion = true;
            return out;
        }
        out.ok = pld::io::fromLibraryJson(raw.toStdString(), out.entries, out.active);
        if (out.ok) return out;
    }

    // No library yet: a session file from 1.3.x becomes the first playlist.
    // The old file is left where it is, so downgrading loses nothing.
    QFile session(configPath("session.json"));
    if (session.open(QIODevice::ReadOnly)) {
        const QByteArray raw = session.readAll();
        session.close();
        if (pld::io::fromLibraryJson(raw.toStdString(), out.entries, out.active)) {
            const QJsonDocument doc = QJsonDocument::fromJson(raw);
            if (doc.isObject() && !out.entries.empty()) {
                const QString loaded = doc.object().value("loadedPath").toString();
                out.entries.front().sourcePath = loaded.toStdString();
            }
            out.ok = true;
            out.migrated = true;
        }
    }
    return out;
}

void SettingsStore::backupLibrary(bool force) {
    const QString source = libraryPath();
    const QString dir = backupDir();
    if (source.isEmpty() || dir.isEmpty() || !QFile::exists(source)) return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && lastBackupMs_ != 0 && now - lastBackupMs_ < kBackupIntervalMs) return;
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    QFile in(source);
    if (!in.open(QIODevice::ReadOnly)) return;
    const QByteArray raw = in.readAll();
    in.close();
    if (raw.isEmpty()) return;
    if (!writeAtomically(dir + "/library-" + stamp + ".json", raw)) {
        blog(LOG_WARNING, "[obs-playlist-deck] library backup failed");
        return;
    }
    lastBackupMs_ = now;

    // Oldest first, so the tail beyond the cap is what goes.
    QDir folder(dir);
    const QFileInfoList files =
        folder.entryInfoList({"library-*.json"}, QDir::Files, QDir::Name | QDir::Reversed);
    for (int i = kMaxBackups; i < files.size(); ++i) QFile::remove(files[i].absoluteFilePath());
}

QStringList SettingsStore::backups() const {
    const QString dir = backupDir();
    if (dir.isEmpty()) return {};
    QStringList out;
    // The names sort chronologically, so newest first is a reversed name sort.
    for (const QFileInfo& info :
         QDir(dir).entryInfoList({"library-*.json"}, QDir::Files, QDir::Name | QDir::Reversed))
        out << info.absoluteFilePath();
    return out;
}

LibraryData SettingsStore::readBackup(const QString& path) const {
    LibraryData out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QByteArray raw = f.readAll();
    f.close();
    out.ok = pld::io::fromLibraryJson(raw.toStdString(), out.entries, out.active);
    return out;
}
