// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "SettingsDialog.hpp"
#include "DeckStyle.hpp"
#include "DeckWidgets.hpp"
#include "Version.hpp"

#include <obs-module.h>

#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QFontComboBox>
#include <QSpinBox>
#include <QFont>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace {
QString T(const char* key) { return QString::fromUtf8(obs_module_text(key)); }

// Secondary text under an option: what it does, in the same dimmed ink the dock
// uses elsewhere, wrapping instead of widening the window.
QLabel* hintLabel(const QString& text, const QPalette& pal) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    QPalette p = label->palette();
    p.setColor(QPalette::WindowText, pld::style::textSecondary(pal));
    label->setPalette(p);
    return label;
}

QLabel* captionLabel(const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}
} // namespace

ToggleLabel::ToggleLabel(const QString& text, QWidget* parent) : QLabel(text, parent) {
    setWordWrap(true);
    setCursor(Qt::PointingHandCursor);
}

void ToggleLabel::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
        emit clicked();
    QLabel::mouseReleaseEvent(event);
}

SettingsDialog::SettingsDialog(const DeckSettings& current, QWidget* parent, const QJsonObject& playbackRecord)
    : QDialog(parent), base_(current) {
    setWindowTitle(T("Settings.Title"));
#ifdef _WIN32
    // Native dark caption, without replacing the dialog window frame.
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        using SetAttr = HRESULT (WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
        if (auto setAttr = reinterpret_cast<SetAttr>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
            const BOOL dark = TRUE;
            const HWND hwnd = reinterpret_cast<HWND>(winId());
            if (FAILED(setAttr(hwnd, 20, &dark, sizeof(dark)))) setAttr(hwnd, 19, &dark, sizeof(dark));
        }
        FreeLibrary(dwm);
    }
#endif
    setSizeGripEnabled(true);
    setMinimumSize(300, 260);
    resize(460, 580);

    const QPalette pal = palette();

    // Check box with a wrapping caption and an optional hint beneath it.
    auto option = [&](const QString& caption, const QString& hint, bool checked,
                      QCheckBox** out) {
        auto* box = new QWidget();
        auto* col = new QVBoxLayout(box);
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(2);
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        auto* check = new QCheckBox();
        check->setChecked(checked);
        check->setAccessibleName(caption);
        auto* text = new ToggleLabel(caption);
        connect(text, &ToggleLabel::clicked, check, &QCheckBox::toggle);
        row->addWidget(check, 0, Qt::AlignTop);
        row->addWidget(text, 1);
        col->addLayout(row);
        if (!hint.isEmpty()) {
            auto* h = hintLabel(hint, pal);
            h->setContentsMargins(check->sizeHint().width() + 6, 0, 0, 0);
            col->addWidget(h);
        }
        *out = check;
        return box;
    };

    // A titled group. Titles are short; everything inside wraps.
    auto group = [&](const QString& title, QVBoxLayout** inner) {
        auto* g = new QGroupBox(title);
        auto* col = new QVBoxLayout(g);
        col->setSpacing(8);
        *inner = col;
        return g;
    };

    auto* tabs = new QTabWidget();
    tabs_ = tabs;
    tabs->setUsesScrollButtons(true);
    auto page = [&](const QString& title) {
        auto* body = new QWidget();
        auto* col = new QVBoxLayout(body);
        col->setContentsMargins(12, 12, 12, 12);
        col->setSpacing(12);
        auto* scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(body);
        tabs->addTab(scroll, title);
        return col;
    };
    auto* bodyCol = page(T("Settings.TabPlaylist"));

    QVBoxLayout* inner = nullptr;

    // ---- Playlist appearance ---------------------------------------------
    bodyCol->addWidget(group(T("Settings.PlaylistAppearance"), &inner));
    inner->addWidget(captionLabel(T("Settings.PlaylistFont")));
    playlistFont_ = new QFontComboBox();
    playlistFont_->setCurrentFont(QFont(current.playlistFont, current.playlistFontSize));
    playlistFont_->setAccessibleName(T("Settings.PlaylistFont"));
    playlistFont_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    inner->addWidget(playlistFont_);
    inner->addWidget(captionLabel(T("Settings.PlaylistFontSize")));
    playlistFontSize_ = new QSpinBox();
    playlistFontSize_->setRange(8, 24);
    playlistFontSize_->setValue(current.playlistFontSize);
    playlistFontSize_->setAccessibleName(T("Settings.PlaylistFontSize"));
    inner->addWidget(playlistFontSize_);
    auto* preview = new QLabel(QStringLiteral("001  [\u25a0\u25a0\u25a0\u25a0NEXT\u25a0\u25a0\u25a0\u25a0]  00:23:42"));
    preview->setWordWrap(true);
    auto refreshPreview = [this, preview]() {
        QFont f(playlistFont_->currentFont().family(), playlistFontSize_->value());
        f.setWeight(QFont::Normal);
        f.setLetterSpacing(QFont::PercentageSpacing, 100);
        preview->setFont(f);
        emit playlistFontPreview(playlistFont_->currentFont().family(), playlistFontSize_->value());
    };
    connect(playlistFont_, &QFontComboBox::currentFontChanged, preview, refreshPreview);
    connect(playlistFontSize_, &QSpinBox::valueChanged, preview, refreshPreview);
    inner->addWidget(preview);
    auto* resetFont = new QPushButton(T("Settings.PlaylistFontReset"));
    connect(resetFont, &QPushButton::clicked, this, [this]() {
        playlistFont_->setCurrentFont(QFont(QStringLiteral("Segoe UI Symbol"), 10));
        playlistFontSize_->setValue(10);
    });
    inner->addWidget(resetFont);
    refreshPreview();
    inner->addWidget(captionLabel(T("Settings.StreamStatusPosition")));
    streamStatusPosition_ = new QComboBox();
    streamStatusPosition_->setAccessibleName(T("Settings.StreamStatusPosition"));
    streamStatusPosition_->addItem(T("Settings.StreamStatusRight"), false);
    streamStatusPosition_->addItem(T("Settings.StreamStatusByProfile"), true);
    streamStatusPosition_->setCurrentIndex(current.streamStatusByProfile ? 1 : 0);
    streamStatusPosition_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    inner->addWidget(streamStatusPosition_);
    bodyCol->addWidget(group(T("Settings.FileAddition"), &inner));
    inner->addWidget(option(T("Settings.PreventDuplicateAdds"), T("Settings.PreventDuplicateAddsTip"), current.preventDuplicateAdds, &preventDuplicateAdds_));

    bodyCol->addStretch(1);
    bodyCol = page(T("Settings.TabPlayback"));
    // ---- Playback ---------------------------------------------------------
    bodyCol->addWidget(group(T("Settings.LastPlayback"), &inner));
    const auto recordTime = [](qint64 ms) {
        const qint64 sec = qMax(qint64(0), ms) / 1000;
        return QStringLiteral("%1:%2:%3").arg(sec/3600,2,10,QLatin1Char('0')).arg(sec/60%60,2,10,QLatin1Char('0')).arg(sec%60,2,10,QLatin1Char('0'));
    };
    QString recordText = T("Settings.NoPlaybackRecord");
    if (!playbackRecord.value("path").toString().isEmpty()) {
        recordText = playbackRecord.value("file").toString() + QStringLiteral("\n") +
            recordTime(playbackRecord.value("positionMs").toInteger()) + QStringLiteral(" / ") +
            recordTime(playbackRecord.value("durationMs").toInteger()) + QStringLiteral("\n") +
            playbackRecord.value("recordedAt").toString();
    }
    auto* recordLabel = captionLabel(recordText);
    recordLabel->setTextFormat(Qt::PlainText);
    recordLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    recordLabel->setToolTip(playbackRecord.value("path").toString().toHtmlEscaped());
    inner->addWidget(recordLabel);
    bodyCol->addWidget(group(T("Settings.SectionPlayback"), &inner));
    inner->addWidget(option(T("Settings.Probe"), QString(), current.enableProbe, &probe_));
    inner->addWidget(option(T("Settings.UnmuteOnStart"), T("Settings.UnmuteOnStartTip"),
                            current.unmuteOnStart, &unmuteOnStart_));
    inner->addWidget(option(T("Settings.SceneResume"), T("Settings.SceneResumeTip"),
                            current.sceneResume, &sceneResume_));
#ifdef Q_OS_WIN
    bodyCol->addWidget(group(T("Settings.SeekPreview"), &inner));
    inner->addWidget(option(T("Settings.SeekPreviewEnable"), T("Settings.SeekPreviewTip"),
                            current.seekPreviewEnabled, &seekPreview_));
    inner->addWidget(captionLabel(T("Settings.SeekPreviewSize")));
    seekPreviewWidth_ = new QComboBox();
    seekPreviewWidth_->setAccessibleName(T("Settings.SeekPreviewSize"));
    seekPreviewWidth_->addItem(T("Settings.SeekPreviewSmall"), 240);
    seekPreviewWidth_->addItem(T("Settings.SeekPreviewNormal"), 320);
    seekPreviewWidth_->addItem(T("Settings.SeekPreviewLarge"), 400);
    const int previewSizeIndex = seekPreviewWidth_->findData(current.seekPreviewWidth);
    seekPreviewWidth_->setCurrentIndex(previewSizeIndex < 0 ? 1 : previewSizeIndex);
    inner->addWidget(seekPreviewWidth_);
    inner->addWidget(captionLabel(T("Settings.SeekPreviewDelay")));
    seekPreviewDelay_ = new QComboBox();
    seekPreviewDelay_->setAccessibleName(T("Settings.SeekPreviewDelay"));
    for (int ms : {100, 200, 300, 500, 800, 1000, 1500, 2000})
        seekPreviewDelay_->addItem(QString::number(ms / 1000.0, 'f', 1) + QStringLiteral(" s"), ms);
    const int previewDelayIndex = seekPreviewDelay_->findData(current.seekPreviewDelayMs);
    seekPreviewDelay_->setCurrentIndex(previewDelayIndex < 0 ? 2 : previewDelayIndex);
    inner->addWidget(seekPreviewDelay_);
    seekPreviewWidth_->setEnabled(current.seekPreviewEnabled);
    seekPreviewDelay_->setEnabled(current.seekPreviewEnabled);
    connect(seekPreview_, &QCheckBox::toggled, seekPreviewWidth_, &QWidget::setEnabled);
    connect(seekPreview_, &QCheckBox::toggled, seekPreviewDelay_, &QWidget::setEnabled);
    bodyCol->addWidget(group(T("Settings.ChapterMarkers"), &inner));
    inner->addWidget(option(T("Settings.ChapterMarkersEnable"), T("Settings.ChapterMarkersTip"),
                            current.chapterMarkersEnabled, &chapterMarkers_));
    inner->addWidget(captionLabel(T("Settings.ChapterSkipWords")));
    chapterSkipWords_ = new QLineEdit(current.chapterSkipWords);
    chapterSkipWords_->setMaxLength(1024);
    chapterSkipWords_->setAccessibleName(T("Settings.ChapterSkipWords"));
    inner->addWidget(chapterSkipWords_);
    inner->addWidget(captionLabel(T("Settings.ChapterSkipPending")));
    inner->addWidget(option(T("Settings.ChapterPartialMatch"), T("Settings.ChapterPartialMatchTip"), current.chapterPartialMatch, &chapterPartialMatch_));
    inner->addWidget(option(T("Settings.OfflineSkip"), T("Settings.OfflineSkipTip"), current.chapterAutoSkip, &offlineSkip_));
    inner->addWidget(captionLabel(T("Settings.ChapterKeepRules")));
    chapterKeepRules_ = new QLineEdit(current.chapterKeepRules);
    chapterKeepRules_->setMaxLength(8192);
    chapterKeepRules_->setAccessibleName(T("Settings.ChapterKeepRules"));
    chapterKeepRules_->setPlaceholderText(T("Settings.ChapterKeepExample"));
    inner->addWidget(chapterKeepRules_);
    inner->addWidget(captionLabel(T("Settings.ChapterKeepTip")));
#endif

    bodyCol->addStretch(1);
    bodyCol = page(T("Settings.TabScenes"));
    // ---- Scenes -----------------------------------------------------------
    bodyCol->addWidget(group(T("Settings.SectionScenes"), &inner));
    inner->addWidget(captionLabel(T("Settings.PanicScene")));
    panicScene_ = new SceneComboBox(T("Settings.PanicSceneNone"), T("Settings.SceneMissing"));
    panicScene_->setScene(current.panicScene);
    panicScene_->setAccessibleName(T("Settings.PanicScene"));
    inner->addWidget(panicScene_);
    inner->addWidget(hintLabel(T("Settings.PanicSceneTip"), pal));

    inner->addSpacing(6);
    inner->addWidget(option(T("Settings.AutoSwitch"), T("Settings.AutoSwitchTip"),
                            current.autoSwitchEnabled, &autoSwitch_));

    auto* switchOptions = new QWidget();
    auto* switchCol = new QVBoxLayout(switchOptions);
    switchCol->setContentsMargins(0, 0, 0, 0);
    switchCol->setSpacing(4);
    switchCol->addWidget(captionLabel(T("Settings.AutoSwitchScene")));
    autoSwitchScene_ =
        new SceneComboBox(T("Settings.AutoSwitchSceneNone"), T("Settings.SceneMissing"));
    autoSwitchScene_->setScene(current.autoSwitchScene);
    autoSwitchScene_->setAccessibleName(T("Settings.AutoSwitchScene"));
    switchCol->addWidget(autoSwitchScene_);
    switchCol->addWidget(captionLabel(T("Settings.AutoSwitchEffect")));
    autoSwitchEffect_ = new QComboBox();
    autoSwitchEffect_->setAccessibleName(T("Settings.AutoSwitchEffect"));
    autoSwitchEffect_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    autoSwitchEffect_->addItem(T("Effect.Cut"), static_cast<int>(pld::SwitchEffect::Cut));
    autoSwitchEffect_->addItem(T("Effect.Fade"), static_cast<int>(pld::SwitchEffect::Fade));
    autoSwitchEffect_->addItem(T("Effect.Stinger"), static_cast<int>(pld::SwitchEffect::Stinger));
    const int effectIndex =
        autoSwitchEffect_->findData(static_cast<int>(current.autoSwitchEffect));
    autoSwitchEffect_->setCurrentIndex(effectIndex >= 0 ? effectIndex : 0);
    switchCol->addWidget(autoSwitchEffect_);
    switchOptions->setEnabled(current.autoSwitchEnabled);
    connect(autoSwitch_, &QCheckBox::toggled, switchOptions, &QWidget::setEnabled);
    inner->addWidget(switchOptions);

    bodyCol->addStretch(1);
    bodyCol = page(T("Settings.TabOther"));
    // ---- Files ------------------------------------------------------------
    bodyCol->addWidget(group(T("Settings.SectionFiles"), &inner));
    inner->addWidget(option(T("Settings.RelativePaths"), T("Settings.RelativePathsTip"),
                            current.relativePaths, &relativePaths_));

    // ---- Language ---------------------------------------------------------
    bodyCol->addWidget(group(T("Settings.Language"), &inner));
    language_ = new QComboBox();
    language_->setAccessibleName(T("Settings.Language"));
    language_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    language_->addItem(T("Lang.Auto"), "auto");
    // Endonyms, not translations: they have to name the language to someone who
    // cannot read the current UI. fromUtf8() states the source encoding rather
    // than trusting the compiler's default narrow-literal charset (see the
    // /utf-8 flag in CMakeLists.txt).
    language_->addItem(QStringLiteral("English"), "en-US");
    language_->addItem(QStringLiteral("Italiano"), "it-IT");
    language_->addItem(QString::fromUtf8("Español"), "es-ES");
    language_->addItem(QString::fromUtf8("Français"), "fr-FR");
    language_->addItem(QStringLiteral("Deutsch"), "de-DE");
    language_->addItem(QString::fromUtf8("Português (BR)"), "pt-BR");
    language_->addItem(QString::fromUtf8("Русский"), "ru-RU");
    language_->addItem(QString::fromUtf8("简体中文"), "zh-CN");
    language_->addItem(QString::fromUtf8("日本語"), "ja-JP");
    language_->addItem(QString::fromUtf8("한국어"), "ko-KR");
    const int languageIndex = language_->findData(current.language);
    language_->setCurrentIndex(languageIndex >= 0 ? languageIndex : 0);
    inner->addWidget(language_);

    // ---- Maintenance ------------------------------------------------------
    bodyCol->addWidget(group(T("Settings.SectionMaintenance"), &inner));
    auto* restoreBtn = new QPushButton(T("Btn.RestoreBackup"));
    auto* updateBtn = new QPushButton(T("Btn.CheckUpdates"));
    inner->addWidget(restoreBtn);
    inner->addWidget(updateBtn);
    inner->addWidget(captionLabel(QStringLiteral("Playlist Deck ") + QString::fromUtf8(PLD_VERSION)));
    connect(restoreBtn, &QPushButton::clicked, this, &SettingsDialog::restoreBackupRequested);
    connect(updateBtn, &QPushButton::clicked, this, &SettingsDialog::checkUpdatesRequested);

    bodyCol->addStretch(1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 8);
    outer->setSpacing(6);
    tabs->setCurrentIndex(qBound(0, current.settingsTab, tabs->count() - 1));
    outer->addWidget(tabs, 1);
    auto* buttonRow = new QHBoxLayout();
    buttonRow->setContentsMargins(12, 0, 12, 0);
    buttonRow->addWidget(buttons);
    outer->addLayout(buttonRow);
}

int SettingsDialog::selectedTab() const { return tabs_ ? tabs_->currentIndex() : 0; }

DeckSettings SettingsDialog::result() const {
    DeckSettings out = base_;
    out.settingsTab = selectedTab();
    out.playlistFont = playlistFont_->currentFont().family();
    out.playlistFontSize = playlistFontSize_->value();
    out.streamStatusByProfile = streamStatusPosition_->currentData().toBool();
    out.enableProbe = probe_->isChecked();
    out.preventDuplicateAdds = preventDuplicateAdds_->isChecked();
    out.relativePaths = relativePaths_->isChecked();
    out.unmuteOnStart = unmuteOnStart_->isChecked();
    out.sceneResume = sceneResume_->isChecked();
    if (chapterMarkers_) out.chapterMarkersEnabled = chapterMarkers_->isChecked();
    if (offlineSkip_) out.chapterAutoSkip = offlineSkip_->isChecked();
    if (chapterPartialMatch_) out.chapterPartialMatch = chapterPartialMatch_->isChecked();
    if (chapterSkipWords_) out.chapterSkipWords = chapterSkipWords_->text();
    if (chapterKeepRules_) out.chapterKeepRules = chapterKeepRules_->text();
    if (seekPreview_) {
        out.seekPreviewEnabled = seekPreview_->isChecked();
        out.seekPreviewWidth = seekPreviewWidth_->currentData().toInt();
        out.seekPreviewDelayMs = seekPreviewDelay_->currentData().toInt();
    }
    out.panicScene = panicScene_->scene().trimmed();
    out.autoSwitchEnabled = autoSwitch_->isChecked();
    out.autoSwitchScene = autoSwitchScene_->scene().trimmed();
    out.autoSwitchEffect = pld::switchEffectFromInt(autoSwitchEffect_->currentData().toInt());
    out.language = language_->currentData().toString();
    return out;
}
