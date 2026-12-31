// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include "SeekPreview.hpp"
#include "ChapterTiming.hpp"
#include <limits>
#include <QApplication>
#include <QByteArray>
#include <QCursor>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QImage>
#include <QHelpEvent>
#include <QFontMetrics>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QSlider>
#include <QToolTip>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr int kPollMs = 10;
constexpr int kMoveDelayMs = 0;
constexpr int kMinLaunchIntervalMs = 500;
constexpr int kWallMs = 2500;
#ifdef Q_OS_WIN
constexpr SIZE_T kMemoryLimit = SIZE_T(256) * 1024 * 1024;
constexpr ULONGLONG kMinFree = 2ULL * 1024 * 1024 * 1024;
constexpr LONGLONG kCpu100ns = 2LL * 10000000;

struct Handle {
    HANDLE h = nullptr;
    Handle() = default;
    explicit Handle(HANDLE v) : h(v == INVALID_HANDLE_VALUE ? nullptr : v) {}
    ~Handle() { reset(); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    void reset(HANDLE v = nullptr) {
        if (h) CloseHandle(h);
        h = v == INVALID_HANDLE_VALUE ? nullptr : v;
    }
    explicit operator bool() const { return h != nullptr; }
};

bool enoughMemory() {
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    return GlobalMemoryStatusEx(&m) && m.ullAvailPhys >= kMinFree && m.ullAvailPageFile >= kMinFree;
}

bool localFile(const QString& path) {
    if (path.size() < 4 || path.size() > 4096 || path.at(1) != QLatin1Char(':') ||
        path.at(2) != QLatin1Char('\\') || path.contains(QLatin1Char('"')) ||
        path.endsWith(QLatin1Char('\\'))) return false;
    const auto root = path.left(3).toStdWString();
    if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) return false;
    const auto native = path.toStdWString();
    const DWORD attributes = GetFileAttributesW(native.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
        !(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
#endif

QString timeText(qint64 ms) {
    const qint64 sec = ms / 1000;
    return QStringLiteral("%1:%2:%3").arg(sec / 3600, 2, 10, QLatin1Char('0'))
        .arg((sec / 60) % 60, 2, 10, QLatin1Char('0')).arg(sec % 60, 2, 10, QLatin1Char('0'));
}
}

struct SeekPreview::Decode {
    enum class Result { Pending, Ready, Failed };
    QByteArray bytes;
    bool jobBusy = false;
#ifdef Q_OS_WIN
    // Close the job first on every exit path; kernel kills all members on close.
    Handle output;
    Handle process;
    Handle job;
    int expected = 0;
    bool chapterMode = false;
    PTP_TIMER deadline = nullptr;
    ~Decode() {
        if (deadline) {
            SetThreadpoolTimer(deadline, nullptr, 0, 0);
            WaitForThreadpoolTimerCallbacks(deadline, TRUE);
            CloseThreadpoolTimer(deadline);
        }
    }
    static void CALLBACK expire(PTP_CALLBACK_INSTANCE, PVOID context, PTP_TIMER) {
        TerminateJobObject(static_cast<HANDLE>(context), 1);
    }
    QElapsedTimer elapsed;
    bool start(const QString& input, qint64 ms, int w, int h, bool chapters = false, bool fast = false) {
        chapterMode = chapters;
        if (!enoughMemory() || (!chapters && ((w != 240 && w != 320 && w != 400) || h != w * 9 / 16)))
            return false;
        const QString exe = chapters ? QStringLiteral("C:\\yt-dlp\\ffprobe.exe") : QStringLiteral("C:\\yt-dlp\\ffmpeg.exe");
        const QString path = QDir::toNativeSeparators(input);
        if (chapters) {
            const QString suffix = QFileInfo(path).suffix().toLower();
            if (suffix != QStringLiteral("mkv") && suffix != QStringLiteral("mp4")) return false;
        }
        if (!localFile(exe) || !localFile(path)) return false;
        expected = chapters ? 128 * 1024 : w * h * 3;
        bytes.reserve(expected);

        // The same name serializes preview requests across OBS instances.
        // An existing job belongs to another instance; do not touch it.
        HANDLE created = CreateJobObjectW(nullptr, L"Local\\PlaylistDeck.SeekPreview.v1");
        const DWORD creationError = GetLastError();
        job.reset(created);
        jobBusy = job && creationError == ERROR_ALREADY_EXISTS;
        if (!job || jobBusy) return false;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE |
            JOB_OBJECT_LIMIT_ACTIVE_PROCESS | JOB_OBJECT_LIMIT_PROCESS_MEMORY |
            JOB_OBJECT_LIMIT_JOB_MEMORY | JOB_OBJECT_LIMIT_PROCESS_TIME;
        limits.BasicLimitInformation.ActiveProcessLimit = 1;
        limits.BasicLimitInformation.PerProcessUserTimeLimit.QuadPart = kCpu100ns;
        limits.ProcessMemoryLimit = kMemoryLimit;
        limits.JobMemoryLimit = kMemoryLimit;
        if (!SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
            return false;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION actual{};
        if (!QueryInformationJobObject(job.h, JobObjectExtendedLimitInformation, &actual, sizeof(actual), nullptr) ||
            (actual.BasicLimitInformation.LimitFlags & limits.BasicLimitInformation.LimitFlags) != limits.BasicLimitInformation.LimitFlags ||
            actual.BasicLimitInformation.ActiveProcessLimit != 1 ||
            actual.BasicLimitInformation.PerProcessUserTimeLimit.QuadPart != kCpu100ns ||
            actual.ProcessMemoryLimit != kMemoryLimit || actual.JobMemoryLimit != kMemoryLimit)
            return false;

        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE r = nullptr, wpipe = nullptr;
        if (!CreatePipe(&r, &wpipe, &sa, static_cast<DWORD>(qMax(65536, expected)))) return false;
        output.reset(r);
        Handle writer(wpipe);
        if (!SetHandleInformation(output.h, HANDLE_FLAG_INHERIT, 0)) return false;
        Handle nul(CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr));
        if (!nul) return false;

        // Use atomic job assignment at process creation (Windows 10+), not a
        // post-launch assignment race. Restrict inherited handles to the pipe
        // and NUL. If either attribute fails, no child is started.
        SIZE_T attrBytes = 0;
        InitializeProcThreadAttributeList(nullptr, 2, 0, &attrBytes);
        if (!attrBytes || attrBytes > 65536) return false;
        std::vector<unsigned char> storage(attrBytes);
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = nul.h;
        si.StartupInfo.hStdError = nul.h;
        si.StartupInfo.hStdOutput = writer.h;
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (!InitializeProcThreadAttributeList(si.lpAttributeList, 2, 0, &attrBytes))
            return false;
        struct AttrCleanup {
            LPPROC_THREAD_ATTRIBUTE_LIST list;
            ~AttrCleanup() { DeleteProcThreadAttributeList(list); }
        } cleanup{si.lpAttributeList};
        HANDLE inherited[] = {writer.h, nul.h};
        HANDLE jobs[] = {job.h};
        if (!UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                inherited, sizeof(inherited), nullptr, nullptr) ||
            !UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST,
                jobs, sizeof(jobs), nullptr, nullptr))
            return false;

        const QString filter = QStringLiteral("scale=%1:%2:force_original_aspect_ratio=decrease:flags=fast_bilinear,format=rgb24,pad=%1:%2:(ow-iw)/2:(oh-ih)/2:black").arg(w).arg(h);
        const QString command = chapters ? QStringLiteral("\"%1\" -v error -max_alloc 16777216 -protocol_whitelist file,pipe -format_whitelist matroska,webm,mov,mp4,m4a,3gp,3g2,mj2 -nofind_stream_info -probesize 1048576 -show_chapters -show_entries chapter=start,end,time_base:chapter_tags=title -of json -i \"%2\"").arg(exe, path) : QStringLiteral("\"C:\\yt-dlp\\ffmpeg.exe\" -nostdin -hide_banner -loglevel error -nostats -max_alloc 67108864 -filter_threads 1 -filter_complex_threads 1 -hwaccel none -threads 1 -max_pixels 8294400 -probesize 5000000 -analyzeduration 2000000 -protocol_whitelist file,pipe -format_whitelist matroska,webm,mov,mp4,m4a,3gp,3g2,mj2,mpegts,mpeg,avi,flv -ss %1 %4 -i \"%2\" -map 0:v:0 -an -sn -dn -frames:v 1 -vf \"%3\" -threads 1 -c:v rawvideo -pix_fmt rgb24 -f rawvideo pipe:1")
            .arg(QString::number(ms / 1000.0, 'f', 3), path, filter, fast ? QStringLiteral("-noaccurate_seek") : QStringLiteral("-accurate_seek"));
        std::wstring cmd = command.toStdWString();
        const std::wstring app = exe.toStdWString();
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(app.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                CREATE_SUSPENDED | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT | BELOW_NORMAL_PRIORITY_CLASS,
                nullptr, L"C:\\yt-dlp", &si.StartupInfo, &pi))
            return false;
        process.reset(pi.hProcess);
        Handle thread(pi.hThread);
        BOOL inJob = FALSE;
        if (!IsProcessInJob(process.h, job.h, &inJob) || !inJob || !enoughMemory()) {
            TerminateProcess(process.h, 1);
            return false;
        }
        {
            deadline = CreateThreadpoolTimer(&Decode::expire, job.h, nullptr);
            if (!deadline) { TerminateProcess(process.h, 1); return false; }
            LARGE_INTEGER relative{};
            relative.QuadPart = -static_cast<LONGLONG>(kWallMs) * 10000;
            FILETIME due{relative.LowPart, static_cast<DWORD>(relative.HighPart)};
            SetThreadpoolTimer(deadline, &due, 0, 0);
        }
        if (ResumeThread(thread.h) != 1) {
            TerminateProcess(process.h, 1);
            return false;
        }
        elapsed.start();
        return true;
    }

    Result poll() {
        if (!process || elapsed.elapsed() >= kWallMs || !enoughMemory()) return Result::Failed;
        const DWORD state = WaitForSingleObject(process.h, 0);
        if (state != WAIT_OBJECT_0 && state != WAIT_TIMEOUT) return Result::Failed;
        char chunk[16384];
        // One raw frame, at most 270000 bytes. No logs, file writes, or cache.
        for (int i = 0; i < 32; ++i) {
            DWORD available = 0;
            if (!PeekNamedPipe(output.h, nullptr, 0, nullptr, &available, nullptr)) {
                if (GetLastError() == ERROR_BROKEN_PIPE) break;
                return Result::Failed;
            }
            if (!available) break;
            if (available > static_cast<DWORD>(expected - bytes.size())) return Result::Failed;
            DWORD got = 0;
            if (!ReadFile(output.h, chunk, (std::min)(available, static_cast<DWORD>(sizeof(chunk))), &got, nullptr) || !got)
                return Result::Failed;
            bytes.append(chunk, static_cast<qsizetype>(got));
        }
        if (state == WAIT_TIMEOUT) return Result::Pending;
        DWORD code = 1;
        return GetExitCodeProcess(process.h, &code) && code == 0 && (chapterMode ? !bytes.isEmpty() : bytes.size() == expected)
            ? Result::Ready : Result::Failed;
    }
#else
    bool start(const QString&, qint64, int, int, bool = false, bool = false) { return false; }
    Result poll() { return Result::Failed; }
#endif
};

SeekPreview::SeekPreview(QSlider* slider, TargetReader readTarget, ValueAt valueAt)
    : QObject(slider), slider_(slider), readTarget_(std::move(readTarget)), valueAt_(std::move(valueAt)) {
    rulePoll_.setInterval(50);
    connect(&rulePoll_, &QTimer::timeout, this, &SeekPreview::pollRuleProbe);
    chapterPoll_.setInterval(50);
    connect(&chapterPoll_, &QTimer::timeout, this, &SeekPreview::pollChapters);
    debounce_.setSingleShot(true);
    poll_.setInterval(kPollMs);
    connect(&debounce_, &QTimer::timeout, this, &SeekPreview::startRequest);
    connect(&poll_, &QTimer::timeout, this, &SeekPreview::pollDecode);
    slider->installEventFilter(this);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState s) {
        if (s != Qt::ApplicationActive) cancel();
    });
}
SeekPreview::~SeekPreview() {
    rulePoll_.stop();
    ruleDecode_.reset();
    ruleResult_ = {};
    chapterPoll_.stop();
    chapterDecode_.reset();
    cancel();
    if (popup_) delete popup_.data();
}
void SeekPreview::configure(bool enabled, int width, int delayMs) {
    cancel();
    frameCache_.clear();
#ifdef Q_OS_WIN
    enabled_ = enabled;
#else
    enabled_ = false;
    Q_UNUSED(enabled);
#endif
    width_ = (width == 240 || width == 400) ? width : 320;
    delayMs_ = qBound(100, delayMs, 2000);
    if (slider_) slider_->setMouseTracking(enabled_);
}
void SeekPreview::stopDecode() {
    poll_.stop();
    decode_.reset();
}
void SeekPreview::cancel() {
    debounce_.stop();
    stopDecode();
    if (popup_) popup_->hide();
    hovering_ = activated_ = false;
    movement_.invalidate();
    value_ = -1;
    request_ = {};
}
bool SeekPreview::sameTarget() const {
    if (request_.path.isEmpty()) return false;
    const Target t = readTarget_();
    return t.path == request_.path && t.durationMs == request_.durationMs;
}
void SeekPreview::configureChapters(bool enabled, ChapterMarkers markers) {
    if (markers) chapterMarkers_ = std::move(markers);
    if (chapterEnabled_ == enabled) return;
    chapterEnabled_ = enabled;
    clearChapters();
}
void SeekPreview::setChapterSkipWords(const QString& words, bool partial) {
    partialMatch_ = partial;
    skipWords_ = words.left(1024).split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (auto& word : skipWords_) word = word.trimmed();
    skipWords_.removeAll(QString());
    publishChapterMarkers();
}
void SeekPreview::setChapterKeepRules(const QString& rules) {
    QString folded = rules.left(8192).toCaseFolded();
    folded.replace(QLatin1Char('\\'), QLatin1Char('/'));
    keepRules_ = pld::parseChapterKeepRules(folded.toStdString());
    publishChapterMarkers();
}
QString SeekPreview::chapterText(qint64 ms, bool range) const {
    if (!chapterEnabled_ || chapters_.isEmpty() || ms < 0) return {};
    const Target t = readTarget_();
    if (t.path != chapterTarget_.path || t.durationMs != chapterTarget_.durationMs) return {};
    for (const auto& ch : chapters_) {
        const long double start = ch.startMs;
        const long double end = ch.endMs;
        if (ms < start || ms >= end || ch.title.isEmpty()) continue;
        if (!range) return ch.title;
        return ch.title + QStringLiteral("\n") + timeText(static_cast<qint64>(start)) +
            QStringLiteral(" - ") + timeText(static_cast<qint64>(end));
    }
    return {};
}
bool SeekPreview::skipCandidate(const QString& title) const {
    if (!keepRules_.empty()) {
        QString path = chapterTarget_.path.toCaseFolded();
        path.replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (pld::keepChapter(keepRules_, path.toStdString(), title.trimmed().toCaseFolded().toStdString()))
            return false;
    }
    for (const auto& word : skipWords_)
        if (partialMatch_ ? title.trimmed().contains(word, Qt::CaseInsensitive) : title.trimmed().compare(word, Qt::CaseInsensitive) == 0) return true;
    return false;
}
void SeekPreview::configureAutoSkip(bool enabled) {
    autoSkipEnabled_ = enabled;
}
qint64 SeekPreview::takeAutoSkip(qint64 positionMs, bool permitted) {
    if (!permitted || !autoSkipEnabled_ || positionMs < 0 || chapters_.isEmpty()) return -1;
    if (skipCooldown_.isValid() && skipCooldown_.elapsed() < 1500) return -1;
    const Target t = readTarget_();
    if (t.path != chapterTarget_.path || t.durationMs != chapterTarget_.durationMs || t.durationMs <= 0) return -1;
    for (int i = 0; i < chapters_.size(); ++i) {
        const auto& ch = chapters_.at(i);
        const long double start = ch.startMs;
        const long double end = ch.endMs;
        if (positionMs < start || positionMs >= end || !skipCandidate(ch.title) || attemptedChapters_.contains(i)) continue;
        attemptedChapters_.append(i);
        qint64 target = static_cast<qint64>(std::ceil(end));
        // For a true terminal chapter, seek near EOF and let the real OBS end
        // signal drive the existing end-mode state machine. Never synthesize an end.
        if (i == chapters_.size() - 1 && target >= t.durationMs - 1)
            target = qMax(qint64(0), t.durationMs - 100);
        else if (target >= t.durationMs - 1000) return -1;
        if (target <= positionMs) return -1;
        skipCooldown_.start();
        return target;
    }
    return -1;
}
void SeekPreview::clearChapters() {
    cancelLastOpenings();
    attemptedChapters_.clear();
    chapterPoll_.stop();
    chapterDecode_.reset();
    chapterTarget_ = {};
    frameCache_.clear();
    cachedFrame_.clear();
    cachedTarget_ = {};
    cachedMs_ = -1;
    chapterAttempts_ = 0;
    chapterAttemptClock_.invalidate();
    chapters_.clear();
    if (chapterMarkers_) chapterMarkers_({});
}
bool SeekPreview::inspectLastOpenings(const QList<QStringList>& groups, LastOpeningResult result) {
    if (ruleResult_ || groups.isEmpty() || groups.size() > 128 || chapterDecode_ || !result) return false;
    for (const auto& group : groups) if (group.isEmpty()) return false;
    stopDecode();
    ruleGroups_ = groups;
    ruleResults_.clear();
    ruleGroup_ = 0;
    ruleCandidate_ = static_cast<int>(groups.front().size()) - 1;
    ruleAttempts_ = 0;
    rulePlaybackPath_ = readTarget_().path;
    ruleResult_ = std::move(result);
    rulePoll_.start();
    return true;
}
void SeekPreview::finishRuleProbe(bool ok) {
    rulePoll_.stop();
    ruleDecode_.reset();
    auto result = std::move(ruleResult_);
    ruleResult_ = {};
    const auto values = ruleResults_;
    ruleGroups_.clear();
    ruleResults_.clear();
    if (result) result(ok, values);
}
void SeekPreview::cancelLastOpenings() { if (ruleResult_) finishRuleProbe(false); }
void SeekPreview::startRuleProbe() {
    if (!ruleResult_ || ruleDecode_) return;
    if (ruleGroup_ >= ruleGroups_.size()) { finishRuleProbe(true); return; }
    if (ruleCandidate_ < 0) {
        ruleResults_.append(0);
        ++ruleGroup_;
        if (ruleGroup_ >= ruleGroups_.size()) { finishRuleProbe(true); return; }
        ruleCandidate_ = static_cast<int>(ruleGroups_[ruleGroup_].size()) - 1;
    }
    if (++ruleAttempts_ > 128) { finishRuleProbe(false); return; }
    ruleDecode_ = std::make_unique<Decode>();
    if (!ruleDecode_->start(ruleGroups_[ruleGroup_][ruleCandidate_], 0, 0, 0, true)) finishRuleProbe(false);
}
void SeekPreview::pollRuleProbe() {
    if (readTarget_().path != rulePlaybackPath_) { finishRuleProbe(false); return; }
    if (!ruleDecode_) { startRuleProbe(); return; }
    const auto outcome = ruleDecode_->poll();
    if (outcome == Decode::Result::Pending) return;
    const QByteArray bytes = outcome == Decode::Result::Ready ? ruleDecode_->bytes : QByteArray{};
    ruleDecode_.reset();
    QJsonParseError error{};
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject() ||
        !doc.object().value(QStringLiteral("chapters")).isArray()) { finishRuleProbe(false); return; }
    const auto chapters = doc.object().value(QStringLiteral("chapters")).toArray();
    if (chapters.size() > 256) { finishRuleProbe(false); return; }
    bool opening = false;
    for (const auto& value : chapters) {
        if (!value.isObject()) { finishRuleProbe(false); return; }
        const auto title = value.toObject().value(QStringLiteral("tags")).toObject().value(QStringLiteral("title")).toString();
        if (pld::chapterKeepType(title.trimmed().toCaseFolded().toStdString()) == pld::KeepOP) opening = true;
    }
    if (opening) {
        ruleResults_.append(ruleCandidate_ + 1);
        ++ruleGroup_;
        if (ruleGroup_ >= ruleGroups_.size()) { finishRuleProbe(true); return; }
        ruleCandidate_ = static_cast<int>(ruleGroups_[ruleGroup_].size()) - 1;
    } else --ruleCandidate_;
}
void SeekPreview::updateChapters() {
    if (ruleResult_) return;
    if ((!chapterEnabled_ && !autoSkipEnabled_) || !slider_ || (!slider_->isVisible() && !autoSkipEnabled_)) return;
    const Target t = readTarget_();
    if (t.path != chapterTarget_.path || t.durationMs != chapterTarget_.durationMs) {
        clearChapters();
        chapterTarget_ = t;
    }
    if (t.path.isEmpty() || t.durationMs <= 0 || chapterDecode_ || chapterAttempts_ >= 4) return;
    if (chapterAttemptClock_.isValid() && chapterAttemptClock_.elapsed() < 1000) return;
    stopDecode(); // metadata takes priority over our own thumbnail child
    ++chapterAttempts_;
    chapterAttemptClock_.start();
    chapterDecode_ = std::make_unique<Decode>();
    if (!chapterDecode_->start(t.path, 0, 0, 0, true)) {
        if (!chapterDecode_->jobBusy) chapterAttempts_ = 4; // never retry safety/format failures
        chapterDecode_.reset();
        return;
    }
    chapterAttempts_ = 4; // successful launch: no automatic retry of failed child
    chapterPoll_.start();
}
void SeekPreview::pollChapters() {
    if (!chapterDecode_) { chapterPoll_.stop(); return; }
    const Target t = readTarget_();
    if ((!chapterEnabled_ && !autoSkipEnabled_) || !slider_ || (!slider_->isVisible() && !autoSkipEnabled_) ||
        t.path != chapterTarget_.path || t.durationMs != chapterTarget_.durationMs) {
        clearChapters();
        return;
    }
    const auto result = chapterDecode_->poll();
    if (result == Decode::Result::Pending) return;
    const QByteArray bytes = result == Decode::Result::Ready ? chapterDecode_->bytes : QByteArray{};
    chapterPoll_.stop();
    chapterDecode_.reset();
    if (hovering_ && !decode_) { if (!debounce_.isActive()) debounce_.start(0); }
    if (bytes.isEmpty()) return;
    QJsonParseError error{};
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return;
    const auto array = doc.object().value(QStringLiteral("chapters")).toArray();
    if (array.size() > 256) return;
    QList<Chapter> parsed;
    for (const auto& value : array) {
        const auto o = value.toObject();
        const auto base = o.value(QStringLiteral("time_base")).toString().split(QLatin1Char('/'));
        if (base.size() != 2) return;
        bool nOk = false, dOk = false;
        const int n = base[0].toInt(&nOk), d = base[1].toInt(&dOk);
        const qint64 start = o.value(QStringLiteral("start")).toInteger(-1);
        const auto endValue = o.value(QStringLiteral("end"));
        const qint64 end = endValue.toInteger(-1);
        if (!nOk || !dOk || n <= 0 || d <= 0 || start < 0) return;
        // ffprobe with -nofind_stream_info reports a missing Matroska
        // ChapterTimeEnd as AV_NOPTS_VALUE (INT64_MIN), not a valid timestamp.
        const bool missingEnd = endValue.isUndefined() || endValue.isNull() ||
            end == std::numeric_limits<qint64>::min();
        if (!missingEnd && end <= start) return;
        const long double a = static_cast<long double>(start) * n * 1000 / d;
        const long double b = missingEnd ? -1 : static_cast<long double>(end) * n * 1000 / d;
        const QString title = o.value(QStringLiteral("tags")).toObject().value(QStringLiteral("title")).toString().left(256);
        parsed.append(Chapter{a, b, title});
    }
    long double previousEnd = 0;
    for (qsizetype i = 0; i < parsed.size(); ++i) {
        auto& ch = parsed[i];
        const auto end = pld::resolveChapterEndMs(
            ch.startMs, ch.endMs < 0 ? std::nullopt : std::optional<long double>(ch.endMs),
            i + 1 < parsed.size() ? std::optional<long double>(parsed.at(i + 1).startMs) : std::nullopt,
            static_cast<long double>(t.durationMs), previousEnd);
        if (!end) return;
        ch.endMs = previousEnd = *end;
    }
    chapters_ = std::move(parsed);
    publishChapterMarkers();
}
void SeekPreview::publishChapterMarkers() {
    if (!chapterMarkers_) return;
    QList<QPair<int, bool>> markers;
    if (chapterEnabled_ && chapterTarget_.durationMs > 0) {
        for (const auto& ch : chapters_) {
            const bool candidate = skipCandidate(ch.title);
            const long double a = ch.startMs;
            markers.append(qMakePair(qBound(0, static_cast<int>(std::llround(a * 1000 / chapterTarget_.durationMs)), 1000), candidate));
        }
    }
    chapterMarkers_(markers);
}
void SeekPreview::validateTarget() {
    updateChapters();
    if (!hovering_) return;
    if (!slider_ || !slider_->isVisible() ||
        !slider_->rect().contains(slider_->mapFromGlobal(QCursor::pos())) ||
        (!request_.path.isEmpty() && !sameTarget())) {
        cancel();
        return;
    }
    if (popup_ && popup_->isVisible()) positionPopup();
}

bool SeekPreview::eventFilter(QObject* watched, QEvent* event) {
    if (watched != slider_.data()) return QObject::eventFilter(watched, event);
    if (event->type() == QEvent::ToolTip && chapterEnabled_ && !enabled_) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const int v = valueAt_(help->pos().x());
        const Target t = readTarget_();
        const QString tip = v >= 0 && v <= 1000 && t.durationMs > 0
            ? chapterText(t.durationMs / 1000 * v + (t.durationMs % 1000) * v / 1000, true) : QString();
        if (!tip.isEmpty()) {
            QToolTip::showText(help->globalPos(), tip.toHtmlEscaped().replace(QStringLiteral("\n"), QStringLiteral("<br>")), slider_);
            return true;
        }
    }
    if (!enabled_) return QObject::eventFilter(watched, event);
    switch (event->type()) {
    case QEvent::Enter:
        hoverAt(slider_->mapFromGlobal(QCursor::pos()));
        break;
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
        hoverAt(static_cast<QMouseEvent*>(event)->position().toPoint());
        break;
    case QEvent::Leave:
    case QEvent::Hide:
    case QEvent::WindowDeactivate:
    case QEvent::Resize:
    case QEvent::EnabledChange:
        cancel();
        break;
    case QEvent::ToolTip:
        // With frame preview enabled, the chapter title belongs only to that
        // popup, not a second tooltip. The preview-off path above is unchanged.
        if (hovering_ && !readTarget_().path.isEmpty()) return true;
        break;
    default: break;
    }
    return QObject::eventFilter(watched, event);
}
void SeekPreview::hoverAt(const QPoint& point) {
    if (!enabled_ || !slider_ || !slider_->isVisible() || !slider_->isEnabled() ||
        !slider_->rect().contains(point)) { cancel(); return; }
    const int v = valueAt_(point.x());
    if (v < 0 || v > 1000) { cancel(); return; }
    anchorX_ = point.x();
    if (hovering_ && value_ == v) {
        if (popup_ && popup_->isVisible()) positionPopup();
        return;
    }
    if (hovering_) movement_.restart();
    hovering_ = true;
    value_ = v;
    // Keep an in-flight frame request alive. Only the newest desired value is queued.
    if (decode_) { if (popup_ && popup_->isVisible()) positionPopup(); return; }
    if (popup_ && popup_->isVisible()) {
        if (cachedTarget_.path != readTarget_().path) popup_->hide();
        else positionPopup();
    }
    if (!debounce_.isActive()) debounce_.start(activated_ ? kMoveDelayMs : delayMs_);
}
void SeekPreview::startRequest() {
    if (!enabled_ || !hovering_ || !slider_ || !slider_->isVisible() ||
        !slider_->rect().contains(slider_->mapFromGlobal(QCursor::pos()))) { cancel(); return; }
    if (decode_) return;
    const Target wanted = readTarget_();
    if (wanted.path.isEmpty() || wanted.durationMs <= 0) { cancel(); return; }
    const qint64 wantedMs = wanted.durationMs / 1000 * value_ + (wanted.durationMs % 1000) * value_ / 1000;
    if (cachedWidth_ == width_ && cachedTarget_.path == wanted.path && cachedTarget_.durationMs == wanted.durationMs) {
        for (const auto& entry : frameCache_) {
            if (entry.ms != wantedMs) continue;
            request_ = wanted; requestedMs_ = wantedMs; activated_ = true; showFrame(entry.bytes); return;
        }
    } else frameCache_.clear();
    if (chapterDecode_ || ruleResult_) return; // metadata takes priority
    if (lastLaunch_.isValid() && lastLaunch_.elapsed() < kMinLaunchIntervalMs) {
        debounce_.start(qMax(1, kMinLaunchIntervalMs - static_cast<int>(lastLaunch_.elapsed())));
        return;
    }
    request_ = readTarget_();
    if (request_.path.isEmpty() || request_.durationMs <= 0) return;
    const qint64 duration = request_.durationMs;
    requestedMs_ = duration / 1000 * value_ + (duration % 1000) * value_ / 1000;
    const qint64 decodeMs = qMin(requestedMs_, qMax(qint64(0), duration - 50));
    fastRequest_ = movement_.isValid() && movement_.elapsed() < 180;
    lastLaunch_.start();
    decode_ = std::make_unique<Decode>();
    if (!decode_->start(request_.path, decodeMs, width_, width_ * 9 / 16, false, fastRequest_)) {
        stopDecode(); // no automatic retry, even on a slow/corrupt file
        return;
    }
    poll_.start();
}
void SeekPreview::pollDecode() {
    if (!decode_ || !hovering_ || !slider_ || !slider_->isVisible() ||
        !slider_->rect().contains(slider_->mapFromGlobal(QCursor::pos()))) { cancel(); return; }
    const auto result = decode_->poll();
    if (result == Decode::Result::Pending) return;
    const QByteArray frame = result == Decode::Result::Ready ? decode_->bytes : QByteArray{};
    stopDecode();
    if (!sameTarget()) { cancel(); return; }
    if (result == Decode::Result::Ready) {
        if (cachedTarget_.path != request_.path || cachedTarget_.durationMs != request_.durationMs || cachedWidth_ != width_) frameCache_.clear();
        if (!fastRequest_) {
            if (frameCache_.size() >= 8) frameCache_.removeFirst();
            frameCache_.append(CachedImage{requestedMs_, frame});
        }
        cachedFrame_ = frame;
        cachedTarget_ = request_;
        cachedMs_ = requestedMs_;
        cachedWidth_ = width_;
        activated_ = true;
        showFrame(frame);
    }
    const qint64 latest = request_.durationMs / 1000 * value_ + (request_.durationMs % 1000) * value_ / 1000;
    if (latest != requestedMs_) debounce_.start(kMoveDelayMs);
    else if (fastRequest_ && result == Decode::Result::Ready) debounce_.start(180);
}
void SeekPreview::showFrame(const QByteArray& bytes) {
    const int h = width_ * 9 / 16;
    if (!slider_ || bytes.size() != width_ * h * 3) return;
    QImage frame(reinterpret_cast<const uchar*>(bytes.constData()), width_, h, width_ * 3,
                 QImage::Format_RGB888);
    QImage image = frame.convertToFormat(QImage::Format_RGB32);
    if (image.isNull()) return;
    {
        QPainter p(&image);
        const QRect strip(0, h - 22, width_, 22);
        p.fillRect(strip, QColor(0, 0, 0, 180));
        QFont font = slider_->font();
        font.setPointSize(11);
        p.setFont(font);
        p.setPen(Qt::white);
        const QString chapter = chapterText(requestedMs_, false);
        const QString line = chapter.isEmpty() ? timeText(requestedMs_) : chapter + QStringLiteral("  |  ") + timeText(requestedMs_);
        p.drawText(strip.adjusted(4, 0, -4, 0), Qt::AlignCenter,
            p.fontMetrics().elidedText(line, Qt::ElideRight, strip.width() - 8));
    }
    if (!popup_) {
        popup_ = new QLabel(slider_, Qt::ToolTip | Qt::FramelessWindowHint |
            Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
        popup_->setAttribute(Qt::WA_ShowWithoutActivating);
        popup_->setAttribute(Qt::WA_TransparentForMouseEvents);
        popup_->setStyleSheet(QStringLiteral("background:#111111; border:1px solid #777777;"));
        popup_->setAlignment(Qt::AlignCenter);
        popup_->setContentsMargins(1, 1, 1, 1);
    }
    popup_->setFixedSize(width_ + 2, h + 2);
    popup_->setPixmap(QPixmap::fromImage(image));
    positionPopup();
    QToolTip::hideText();
    popup_->show();
}
void SeekPreview::positionPopup() {
    if (!slider_ || !popup_) return;
    const QPoint anchor = slider_->mapToGlobal(QPoint(anchorX_, slider_->rect().center().y()));
    QScreen* screen = QGuiApplication::screenAt(anchor);
    if (!screen) screen = slider_->screen();
    if (!screen) return;
    const QRect area = screen->availableGeometry();
    const int x = qBound(area.left(), anchor.x() - popup_->width() / 2,
                         qMax(area.left(), area.right() - popup_->width() + 1));
    int y = anchor.y() - 11 - popup_->height();
    if (y < area.top()) y = anchor.y() + 11;
    y = qBound(area.top(), y, qMax(area.top(), area.bottom() - popup_->height() + 1));
    popup_->move(x, y);
}
