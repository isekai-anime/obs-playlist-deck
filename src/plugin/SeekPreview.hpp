// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "ChapterKeep.hpp"
#include <QObject>
#include <QByteArray>
#include <QPointer>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>
#include <QList>
#include <QPair>
#include <functional>
#include <memory>

class QSlider;
class QLabel;
class QByteArray;

// Hover-only frame preview. Never seeks or writes to an OBS source.
class SeekPreview final : public QObject {
public:
    struct Target { QString path; qint64 durationMs = 0; };
    using TargetReader = std::function<Target()>;
    using ValueAt = std::function<int(int)>;
    SeekPreview(QSlider* slider, TargetReader readTarget, ValueAt valueAt);
    ~SeekPreview() override;
    void configure(bool enabled, int width, int delayMs);
    void cancel();
    void validateTarget();
    using ChapterMarkers = std::function<void(const QList<QPair<int, bool>>&)>;
    void configureChapters(bool enabled, ChapterMarkers markers = {});
    void clearChapters();
    void setChapterSkipWords(const QString& words, bool partial = false);
    void setChapterKeepRules(const QString& rules);
    void configureAutoSkip(bool enabled);
    qint64 takeAutoSkip(qint64 positionMs, bool permitted);
    // Explicit metadata-only request; reuse the existing one-child bounded job.
    using LastOpeningResult = std::function<void(bool, const QList<int>&)>;
    bool inspectLastOpenings(const QList<QStringList>& groups, LastOpeningResult result);
    void cancelLastOpenings();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    struct Decode;
    void hoverAt(const QPoint& point);
    void startRequest();
    void pollDecode();
    void stopDecode();
    void showFrame(const QByteArray& bytes);
    void positionPopup();
    bool sameTarget() const;
    QPointer<QSlider> slider_;
    QPointer<QLabel> popup_;
    TargetReader readTarget_;
    ValueAt valueAt_;
    QString chapterText(qint64 ms, bool range) const;
    QStringList skipWords_;
    QString rulePlaybackPath_;
    std::vector<pld::ChapterKeepRule> keepRules_;
    bool partialMatch_ = false;
    bool autoSkipEnabled_ = false;
    QElapsedTimer skipCooldown_;
    QList<int> attemptedChapters_;
    bool skipCandidate(const QString& title) const;
    void publishChapterMarkers();
    void updateChapters();
    void pollChapters();
    ChapterMarkers chapterMarkers_;
    struct Chapter { long double startMs, endMs; QString title; };
    QList<Chapter> chapters_;
    QTimer chapterPoll_;
    QTimer rulePoll_;
    std::unique_ptr<Decode> ruleDecode_;
    QList<QStringList> ruleGroups_;
    QList<int> ruleResults_;
    LastOpeningResult ruleResult_;
    int ruleGroup_ = 0, ruleCandidate_ = -1, ruleAttempts_ = 0;
    void startRuleProbe();
    void pollRuleProbe();
    void finishRuleProbe(bool ok);

    std::unique_ptr<Decode> chapterDecode_;
    Target chapterTarget_;
    int chapterAttempts_ = 0;
    QElapsedTimer chapterAttemptClock_;
    bool chapterEnabled_ = false;
    QTimer debounce_;
    QTimer poll_;
    QElapsedTimer lastLaunch_;
    QElapsedTimer movement_;
    bool fastRequest_ = false;
    std::unique_ptr<Decode> decode_;
    Target request_;
    qint64 requestedMs_ = 0;
    struct CachedImage { qint64 ms; QByteArray bytes; };
    QList<CachedImage> frameCache_;
    QByteArray cachedFrame_;
    Target cachedTarget_;
    qint64 cachedMs_ = -1;
    int cachedWidth_ = 0;
    bool enabled_ = false;
    bool hovering_ = false;
    bool activated_ = false;
    int value_ = -1;
    int anchorX_ = 0;
    int width_ = 320;
    int delayMs_ = 300;
};
