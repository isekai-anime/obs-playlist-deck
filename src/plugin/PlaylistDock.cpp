// SPDX-License-Identifier: GPL-2.0-or-later
#include "PlaylistDock.hpp"
#include "DeckStyle.hpp"
#include "DeckWidgets.hpp"
#include "Format.hpp"
#include "Heal.hpp"
#include "MediaPath.hpp"
#include "WorkGroups.hpp"
#include "PlaylistIO.hpp"
#include "PlaylistModel.hpp"
#include "PlaylistView.hpp"
#include "Schedule.hpp"
#include "SceneSwitch.hpp"
#include "SettingsDialog.hpp"
#include "SeekPreview.hpp"
#include "UpdateChecker.hpp"
#include "VendorBridge.hpp"
#include "Version.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/bmem.h>

#include <QAbstractItemView>
#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QSet>
#include <QClipboard>
#include <QCryptographicHash>
#include <QLockFile>
#include <QMimeData>
#include <QDropEvent>
#include <QJsonArray>
#include <QStorageInfo>
#include <QGuiApplication>
#include <QApplication>
#include <QScreen>
#include <QItemSelection>
#include <QProcess>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QDesktopServices>
#include <QDockWidget>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFontInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QScrollBar>
#include <QMenu>
#include <QPainter>
#include <QPaintEvent>
#include <QRegion>
#include <QResizeEvent>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QShortcut>
#include <QSize>
#include <QSlider>
#include <QMouseEvent>
#include <QStyleOptionSlider>
#include <QSignalBlocker>
#include <QElapsedTimer>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTextCharFormat>
#include <QSvgRenderer>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>
#include <QScopedValueRollback>

#include <algorithm>
#include <numeric>
#include <QCollator>
#include <cstring>
#include <set>
#include <utility>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifndef PLD_VERSION
#define PLD_VERSION "0.0.0"
#endif

using namespace pld;

namespace {
#ifdef Q_OS_WIN
constexpr wchar_t kDeckSnapProperty[] = L"PlaylistDeck.FloatingSnap.v1";
struct DeckSnapWindows {
    HWND self;
    QList<RECT> rects;
    int visited = 0;
};
BOOL CALLBACK collectDeckSnapWindows(HWND hwnd, LPARAM param) {
    auto& c = *reinterpret_cast<DeckSnapWindows*>(param);
    if (++c.visited > 512 || c.rects.size() >= 32) return FALSE;
    if (hwnd == c.self || !IsWindowVisible(hwnd) || IsIconic(hwnd) ||
        !GetPropW(hwnd, kDeckSnapProperty)) return TRUE;
    RECT r{};
    if (GetWindowRect(hwnd, &r) && r.right > r.left && r.bottom > r.top)
        c.rects.append(r);
    return TRUE;
}

// Make only the floating Deck's existing native window independent. OBS
// keeps its QWidget parent, dock registration and destruction responsibility.
bool configureIndependentDeckWindow(QDockWidget* dock) {
    if (!dock || !dock->isFloating() || !dock->isWindow()) return false;
    auto* window = dock->windowHandle();
    if (!window || !window->isTopLevel()) return false;
    const HWND hwnd = reinterpret_cast<HWND>(dock->winId());
    DWORD pid = 0;
    if (!hwnd || !IsWindow(hwnd) || !GetWindowThreadProcessId(hwnd, &pid) ||
        pid != GetCurrentProcessId() || (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD))
        return false;

    const HWND owner = GetWindow(hwnd, GW_OWNER);
    const QPointer<QWindow> transient = window->transientParent();
    const LONG_PTR originalEx = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    const LONG_PTR wantedEx = (originalEx | WS_EX_APPWINDOW) & ~LONG_PTR(WS_EX_TOOLWINDOW);
    if (!owner && !transient && wantedEx == originalEx) {
        dock->setAttribute(Qt::WA_QuitOnClose, false);
        return true;
    }

    // Keep the Qt transient-parent hint consistent with the real Win32 owner
    // so a subsequent show/restore cannot silently reattach it to OBS.
    if (transient) window->setTransientParent(nullptr);
    if (owner) SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, 0);
    bool ok = GetWindow(hwnd, GW_OWNER) == nullptr;
    const bool changeStyle = wantedEx != originalEx;
    const bool reshow = ok && changeStyle && IsWindowVisible(hwnd) && !IsIconic(hwnd);
    if (reshow) ShowWindow(hwnd, SW_HIDE);
    if (ok && changeStyle) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, wantedEx);
        ok = GetWindowLongPtrW(hwnd, GWL_EXSTYLE) == wantedEx;
        if (ok)
            ok = SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                SWP_NOOWNERZORDER | SWP_NOACTIVATE) != FALSE;
    }
    if (!ok) {
        // Do not offer a minimize button without a recoverable taskbar window.
        if (changeStyle) {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, originalEx);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                SWP_NOOWNERZORDER | SWP_NOACTIVATE);
        }
        if (owner) SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
        if (transient) window->setTransientParent(transient.data());
    }
    if (reshow) ShowWindow(hwnd, SW_SHOWNA);
    if (ok) dock->setAttribute(Qt::WA_QuitOnClose, false);
    return ok && GetWindow(hwnd, GW_OWNER) == nullptr &&
        (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & (WS_EX_APPWINDOW | WS_EX_TOOLWINDOW)) == WS_EX_APPWINDOW;
}
#endif

// OBS 33.0.3 Yami variants: match the applied palette, not the saved
// Appearance config (which does not reflect live previews).
QColor floatingTitleBackground(const QPalette& pal) {
    const QColor window = pal.color(QPalette::Window);
    const QColor base = pal.color(QPalette::Base);
    struct Variant { const char* window; const char* base; const char* title; };
    static const Variant variants[] = {
        {"#101010", "#181819", "#181819"}, // Acri
        {"#3a393a", "#1f1e1f", "#464546"}, // Classic
        {"#1d1f26", "#272a33", "#323540"}, // Default
        {"#212121", "#2f2f2f", "#393939"}, // Grey
        {"#d3d3d3", "#e5e5e5", "#ececec"}, // Light
        {"#31363b", "#232629", "#232629"}, // Rachni
    };
    for (const auto& variant : variants)
        if (window == QColor(variant.window) && base == QColor(variant.base))
            return QColor(variant.title);
    return base; // custom/system theme: use its own live surface
}

// Playback text uses the live host theme, just like the playlist delegate.
bool lightPlaybackTheme() {
    return floatingTitleBackground(QApplication::palette()).lightness() >= 128;
}

QColor playbackInk() {
    return lightPlaybackTheme() ? QColor("#005BE6") : QColor("#78B8FF");
}

// A one-pixel inner edge: preserve the rectangular snap geometry and hit area.
QColor floatingFrameInk(const QPalette& pal) {
    return floatingTitleBackground(pal).lightness() < 128 ? QColor("#55585c") : QColor("#b8b8b8");
}

QString floatingTitleSheet(const QPalette& pal) {
    const QColor bg = floatingTitleBackground(pal);
    const QString ink = bg.lightness() < 128 ? QStringLiteral("#eeeeee") : QStringLiteral("#414141");
    const QString hover = bg.lightness() < 128 ? QStringLiteral("rgba(255,255,255,24)") :
                                                QStringLiteral("rgba(0,0,0,24)");
    const QString pressed = bg.lightness() < 128 ? QStringLiteral("rgba(255,255,255,40)") :
                                                  QStringLiteral("rgba(0,0,0,40)");
    return QStringLiteral(
        "QWidget#pldFloatingTitle { background:%1; border:0; border-radius:0px; border-top:1px solid %3; border-left:1px solid %3; border-right:1px solid %3; }"
        "QLabel { color:%2; background:transparent; font-size:14px; font-weight:600; }"
        "QPushButton { color:%2; background:transparent; border:0; padding:0; border-radius:2px; }"
        "QPushButton#pldTitleMinimize:hover { background:%4; }"
        "QPushButton#pldTitleMinimize:pressed { background:%5; }"
        "QPushButton#pldTitleClose:hover { background:#b63d3d; }"
        "QPushButton#pldTitleClose:pressed { background:#9f3030; }")
        .arg(bg.name(), ink, floatingFrameInk(pal).name(), hover, pressed);
}

// The relocated opacity control retains R79's visible track and Acri accent.
QString opacitySliderSheet(const QPalette& pal) {
    const QColor bg = floatingTitleBackground(pal);
    const QString ink = bg.lightness() < 128 ? QStringLiteral("#eeeeee") : QStringLiteral("#414141");
    const QString track = bg.lightness() < 128 ? QStringLiteral("#777777") : QStringLiteral("#999999");
    QColor fill = pal.color(QPalette::Highlight);
    if (pal.color(QPalette::Window) == QColor("#101010") &&
        pal.color(QPalette::Base) == QColor("#181819"))
        fill = QColor("#569cff");
    return QStringLiteral(
        "QSlider::groove:horizontal { height:2px; background:%2; border:0; }"
        "QSlider::sub-page:horizontal { background:%3; }"
        "QSlider::add-page:horizontal { background:%2; }"
        "QSlider::handle:horizontal { background:%1; width:12px; margin:-5px 0; border:0; border-radius:2px; }")
        .arg(ink, track, fill.name());
}

const char* kReleasesUrl = "https://github.com/angeloruggieridj/obs-playlist-deck/releases";

// Localized string lookup (falls back to the key if a translation is missing).
QString T(const char* key) { return QString::fromUtf8(obs_module_text(key)); }

// One caption-button footprint and one geometric centre for both symbols.
class FloatingCaptionButton final : public QPushButton {
public:
    enum class Glyph { Minimize, Close };
    FloatingCaptionButton(Glyph glyph, QWidget* parent) : QPushButton(parent), glyph_(glyph) {
        setObjectName(glyph_ == Glyph::Close ? QStringLiteral("pldTitleClose") :
                                             QStringLiteral("pldTitleMinimize"));
        setFixedSize(28, 28);
        setFocusPolicy(Qt::StrongFocus);
        const QString name = T(glyph_ == Glyph::Close ? "Window.Close" : "Window.Minimize");
        setAccessibleName(name);
        setToolTip(name);
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        QPushButton::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = floatingTitleBackground(QApplication::palette()).lightness() < 128;
        QColor ink = dark ? QColor("#eeeeee") : QColor("#414141");
        if (glyph_ == Glyph::Close && (underMouse() || isDown()) && isEnabled()) ink = Qt::white;
        if (!isEnabled()) ink.setAlpha(90);
        const QPointF centre = QRectF(rect()).center();
        constexpr qreal half = 5.5;
        painter.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
        if (glyph_ == Glyph::Close) {
            painter.drawLine(centre + QPointF(-half, -half), centre + QPointF(half, half));
            painter.drawLine(centre + QPointF(-half, half), centre + QPointF(half, -half));
        } else {
            painter.drawLine(centre + QPointF(-half, 0), centre + QPointF(half, 0));
        }
        if (hasFocus() && !underMouse()) {
            painter.setPen(QPen(ink, 1.0, Qt::DotLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 2, 2);
        }
    }
private:
    Glyph glyph_;
};

// Replace the font-dependent bullet with an ink-centred, DPI-scaled circle.
class StreamStatusDot final : public QLabel {
public:
    explicit StreamStatusDot(QWidget* parent) : QLabel(parent) {}
    void setReference(QLabel* label) { reference_ = label; }
    void setInk(const QColor& color) { ink_ = color; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        if (text().isEmpty()) return;
        QPointF centre = QRectF(contentsRect()).center();
        if (reference_ && !reference_->text().isEmpty()) {
            const QFontMetricsF metrics(reference_->font());
            const QRectF ink = metrics.tightBoundingRect(reference_->text());
            if (!ink.isEmpty())
                centre.ry() += metrics.ascent() - metrics.height() / 2.0 + ink.center().y();
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink_);
        painter.drawEllipse(centre, 3.2, 3.2);
    }
private:
    QPointer<QLabel> reference_;
    QColor ink_;
};

// Shift one toolbar row without changing its parent card geometry or
// touching the lower action row. The right edge remains anchored; the
// available stretch area grows by the same amount as the leftward offset.
class LeftShiftHBoxLayout final : public QHBoxLayout {
public:
    explicit LeftShiftHBoxLayout(int offset) : offset_(offset) {}
    void setGeometry(const QRect& rect) override {
        QHBoxLayout::setGeometry(rect.adjusted(-offset_, 0, 0, 0));
    }
private:
    int offset_;
};


// The profile is the only flexible title-bar column. Its full name never
// participates in the dock's minimum width; resizing only changes the elision.
class StreamProfileLabel final : public QLabel {
public:
    explicit StreamProfileLabel(QWidget* parent) : QLabel(parent) {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setMinimumWidth(0);
        setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setTextFormat(Qt::PlainText);
        setTextInteractionFlags(Qt::NoTextInteraction);
    }

    void setProfileName(const QString& name) {
        if (name_ == name) return;
        name_ = name;
        if (adjacentStatus_) updateGeometry();
        updateElision();
    }

    void setAdjacentStatus(bool adjacent) {
        if (adjacentStatus_ == adjacent) return;
        adjacentStatus_ = adjacent;
        // In compact mode the full name is the preferred width, but a narrow
        // dock can still elide it. The right-aligned mode keeps its old policy.
        setSizePolicy(adjacent ? QSizePolicy::Preferred : QSizePolicy::Ignored,
                      QSizePolicy::Preferred);
        updateGeometry();
    }

    QSize sizeHint() const override {
        QSize hint = QLabel::sizeHint();
        if (adjacentStatus_) {
            const QString full = name_.isEmpty() ? QString() :
                QStringLiteral("\u3010") + name_ + QStringLiteral("\u3011");
            const int fullWidth = fontMetrics().horizontalAdvance(full);
            hint.setWidth(qMax(hint.width(), fullWidth +
                          contentsMargins().left() + contentsMargins().right() +
                          2 * margin() + 2));
        }
        return hint;
    }

    QSize minimumSizeHint() const override {
        QSize hint = QLabel::minimumSizeHint();
        if (adjacentStatus_) hint.setWidth(0);
        return hint;
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QLabel::resizeEvent(event);
        updateElision();
    }

    void changeEvent(QEvent* event) override {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange ||
            event->type() == QEvent::StyleChange) {
            if (adjacentStatus_) updateGeometry();
            updateElision();
        }
    }

private:
    void updateElision() {
        const QString left = QStringLiteral("\u3010");
        const QString right = QStringLiteral("\u3011");
        const int available = qMax(0, contentsRect().width());
        const int inner = available - fontMetrics().horizontalAdvance(left + right);
        const QString shown = name_.isEmpty() ? QString() :
            inner >= fontMetrics().horizontalAdvance(QStringLiteral("\u2026"))
                ? left + fontMetrics().elidedText(name_, Qt::ElideRight, inner) + right
                : fontMetrics().elidedText(left + name_ + right, Qt::ElideRight, available);
        if (text() != shown) setText(shown);
        if (toolTip() != name_) setToolTip(name_);
    }

    QString name_;
    bool adjacentStatus_ = false;
};

// Toolbar metrics, in logical pixels. The glyph matches what tintedIcon()
// rasterizes; the square keeps a row of icon-only buttons as narrow as the dock
// allows while staying a comfortable click target.
constexpr int kIconPx = pld::style::kIconPx;
constexpr int kButtonPx = pld::style::kButtonPx;
constexpr int kLoopArtworkPx = 17;

// Match the visible extent of the unmodified refresh SVG. The transport
// glyphs intentionally have larger intrinsic padding than outline icons.
bool isLoopModeIcon(const QString& resource) {
    return resource.startsWith(QStringLiteral("<svg")) &&
           resource.contains(QStringLiteral("M3 10 A9 9 0 0 1 19 6"));
}

// Optical alignment derived from the SVG geometry, not the clipped R56 raster.
// Loop centroid: x=11.995/24; next-forward centroid: x=11.191/24.
// R57 screenshot pixel-centroid delta was +2.63 device px (Loop right of Next).
// At 125% DPI this adds a -2.10 logical px correction; total Loop offset -2.9px.
bool isPaddedActionIcon(const QString& resource) {
    return resource.endsWith(QStringLiteral("/settings.svg")) ||
           resource.endsWith(QStringLiteral("/search.svg"));
}

qreal toolbarOpticalOffsetX(const QString& resource) {
    // Per-glyph optical corrections measured from the R51 toolbar screenshot.
    // Button cells and row spacing stay fixed; only SVG artwork is translated.
    if (resource.endsWith(QStringLiteral("/folder-open.svg"))) return -1.0;
    // Settings and search SVGs already have asymmetric paths inside their
    // 24px viewBox. Do not shift the 20px raster canvas: doing so clips the
    // gear's left teeth and makes the magnifier visibly left-heavy.
    // The visible blue circular-arrow control is the custom Loop-mode SVG, not refresh.svg.
    // Its first path identifies only that generated control; keep the other mode icons unchanged.
    if (isLoopModeIcon(resource)) return -2.9;
    // Refresh SVG spans its full viewBox; shifting the raster clips the left arrow.
    if (resource.endsWith(QStringLiteral("/refresh.svg"))) return 0.0;
    if (resource.contains(QStringLiteral("M2 6 H5 C10 6 14 18 19 18 H22"))) return -2.0;
    if (resource.contains(QStringLiteral("M4 10 V5 H20"))) return -1.0;
    return 0.0;
}

int toolbarIconSize(const QString& resource) {
    if (isLoopModeIcon(resource)) return kButtonPx;
    if (resource.endsWith(QStringLiteral("/refresh.svg"))) return kIconPx;
    if (resource.endsWith(QStringLiteral("/skip-back.svg")) ||
        resource.endsWith(QStringLiteral("/skip-forward.svg")) ||
        resource.endsWith(QStringLiteral("/pause.svg"))) return 24;
    if (resource.endsWith(QStringLiteral("/stop.svg"))) return 26;
    if (resource.endsWith(QStringLiteral("/play.svg"))) return 22;
    if (resource.endsWith(QStringLiteral("/volume.svg")) ||
        resource.endsWith(QStringLiteral("/volume-x.svg"))) return 19;
    if (resource.endsWith(QStringLiteral("/save.svg"))) return 19;
    if (resource.endsWith(QStringLiteral("/folder-open.svg")) ||
        resource.endsWith(QStringLiteral("/search.svg"))) return 20;
    if (resource.endsWith(QStringLiteral("/library.svg"))) return 19;
    if (resource.endsWith(QStringLiteral("/chevron-up.svg")) ||
        resource.endsWith(QStringLiteral("/chevron-down.svg"))) return 24;
    if (resource.startsWith(QStringLiteral("<svg"))) return 17;
    return kIconPx;
}

// Timings, named rather than sprinkled through the file as bare numbers.
constexpr int kTitleProfileGap = 5;     // same title-to-profile gap in both placements
constexpr int kTickMs = 500;             // playback position refresh
constexpr int kStatusFadeMs = 6000;      // how long a transient status stays up
constexpr int kLibraryDebounceMs = 800;  // coalesces bursts of library writes
constexpr int kWatchDebounceMs = 1200;   // lets a file finish being copied in
constexpr int kDurationRetryMs = 400;    // re-read a duration the decoder had not filled in
constexpr int kDurationRetries = 4;
constexpr int kTransitionRestoreMs = 20000; // gives up waiting for the stop event after this
constexpr int kScheduleWarnSeconds = 10; // how early the countdown appears
constexpr qint64 kStateEventMs = 1000;   // vendor playback-state event rate
constexpr qint64 kMaxPlaylistBytes = 10ll * 1024 * 1024; // refuse absurd playlist files

// Draws a row as three zones — index, title, duration — so durations line up in
// a column that can be scanned, and the playing item is marked by an accent bar
// rather than by a full-width highlight that fights the OBS theme.
// List-only fixed duration format; leave playback and aggregate formats intact.
QString listDuration(long long ms) {
    if (ms < 0) return {};
    const long long sec = ms / 1000;
    return QStringLiteral("%1:%2:%3")
        .arg(sec / 3600, 2, 10, QLatin1Char('0'))
        .arg((sec / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(sec % 60, 2, 10, QLatin1Char('0'));
}

// Click anywhere on the horizontal track, or drag the existing handle.
class SeekSlider final : public QSlider {
public:
    explicit SeekSlider(QWidget* parent = nullptr) : QSlider(Qt::Horizontal, parent) {}

    int previewValueAt(int x) const {
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        const QRect groove = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
        const int span = groove.width() - handle.width();
        if (span <= 0) return -1;
        const int pixel = qBound(0, x - handle.width() / 2 - groove.left(), span);
        return QStyle::sliderValueFromPosition(minimum(), maximum(), pixel, span, opt.upsideDown);
    }

    void setChapterMarkers(const QList<QPair<int, bool>>& markers) {
        chapterMarkers_ = markers;
        update();
    }
    void clearPending() { pending_.invalidate(); }
    void expectPosition(long long target) {
        target_ = target;
        pending_.start();
    }
    long long displayPosition(long long actual) {
        if (!pending_.isValid()) return actual;
        if (pending_.elapsed() >= 1000 ||
            (actual >= target_ - 250 && actual <= target_ + 1000)) {
            clearPending();
            return actual;
        }
        return target_;
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        QSlider::paintEvent(event);
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        const QRect groove = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
        const int span = groove.width() - handle.width();
        if (span <= 0) return;
        QPainter painter(this);
        for (const auto& marker : chapterMarkers_) {
            painter.setPen(QPen(marker.second ? QColor(255, 183, 77) : palette().color(QPalette::Text), 2, Qt::SolidLine, Qt::FlatCap));
            const int x = groove.left() + handle.width() / 2 +
                QStyle::sliderPositionFromValue(minimum(), maximum(), marker.first, span, opt.upsideDown);
            if (marker.first > 0 && marker.first < 1000)
                painter.drawLine(x, groove.center().y() - 3, x, groove.center().y() + 4);
        }
        // Preserve the existing handle geometry and hit mapping, paint only its visible center.
        const int x = groove.left() + handle.width() / 2 + QStyle::sliderPositionFromValue(minimum(), maximum(), sliderPosition(), span, opt.upsideDown);
        painter.fillRect(QRect(x - 1, groove.center().y() - 8, 2, 18), QColor(255,255,255));
    }
    bool event(QEvent* event) override {
        if (dragging_ && (event->type() == QEvent::UngrabMouse ||
                          event->type() == QEvent::WindowDeactivate ||
                          event->type() == QEvent::Hide ||
                          (event->type() == QEvent::EnabledChange && !isEnabled()))) {
            dragging_ = false;
            const QSignalBlocker block(this);
            setSliderDown(false);
        }
        return QSlider::event(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) {
            QSlider::mousePressEvent(event);
            return;
        }
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt,
                                                     QStyle::SC_SliderHandle, this);
        const QPoint p = event->position().toPoint();
        offset_ = handle.width() / 2; // direct click, including immediately beside the handle
        clearPending();
        dragging_ = true;
        setSliderDown(true);
        moveTo(p.x());
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (!dragging_) {
            QSlider::mouseMoveEvent(event);
            return;
        }
        if (event->buttons() & Qt::LeftButton) {
            moveTo(event->position().toPoint().x());
        } else {
            dragging_ = false;
            const QSignalBlocker block(this);
            setSliderDown(false);
        }
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (!dragging_ || event->button() != Qt::LeftButton) {
            QSlider::mouseReleaseEvent(event);
            return;
        }
        moveTo(event->position().toPoint().x());
        dragging_ = false;
        setSliderDown(false); // existing sliderReleased handler commits exactly once
        event->accept();
    }

private:
    void moveTo(int x) {
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        const QRect groove = style()->subControlRect(QStyle::CC_Slider, &opt,
                                                     QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt,
                                                     QStyle::SC_SliderHandle, this);
        const int span = groove.width() - handle.width();
        if (span <= 0) return;
        const int pixel = qBound(0, x - offset_ - groove.left(), span);
        setSliderPosition(QStyle::sliderValueFromPosition(minimum(), maximum(),
                                                          pixel, span, opt.upsideDown));
    }

    QList<QPair<int, bool>> chapterMarkers_;
    bool dragging_ = false;
    int offset_ = 0;
    QElapsedTimer pending_;
    long long target_ = 0;
};

QString seekTimeText(long long cur, long long dur) {
    const long long remaining = std::max(0LL, dur - cur);
    return QStringLiteral("%1 / %2 / %3")
        .arg(listDuration(cur), listDuration(remaining), listDuration(dur));
}

// Paint the floating dock's content with an alpha channel only in the
// list viewport. The toolbar, title, list frame and scrollbars stay opaque.
class PlaylistAlphaRoot final : public QWidget {
public:
    explicit PlaylistAlphaRoot(QWidget* parent) : QWidget(parent) {}
    void setListBackground(QWidget* viewport, int opacity, bool floating) {
        viewport_ = viewport;
        opacity_ = qBound(30, opacity, 100);
        floating_ = floating;
        update();
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        if (!floating_ || !viewport_ || !isAncestorOf(viewport_)) {
            QWidget::paintEvent(event);
            return;
        }
        const QRect listRect(viewport_->mapTo(this, QPoint(0, 0)), viewport_->size());
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.setClipRegion(event->region());
        QColor surface = palette().color(QPalette::Window);
        surface.setAlpha(255);
        painter.save();
        painter.setClipRegion(QRegion(rect()).subtracted(QRegion(listRect)), Qt::IntersectClip);
        painter.fillRect(rect(), surface);
        painter.restore();
        // Keep the approved PotPlayer grey on dark themes; light themes need
        // a matching light base for their dark playlist text.
        QColor base = pld::style::isDark(palette()) ? QColor(68, 70, 72)
                                                   : palette().color(QPalette::Base);
        base.setAlpha(qRound(255.0 * opacity_ / 100.0));
        painter.fillRect(listRect, base);
        // Draw inside the existing opaque outer margins, never over the list.
        const QColor edge = floatingFrameInk(QApplication::palette());
        painter.fillRect(QRect(0, 0, 1, height()), edge);
        painter.fillRect(QRect(width() - 1, 0, 1, height()), edge);
        painter.fillRect(QRect(0, height() - 1, width(), 1), edge);
    }
private:
    QPointer<QWidget> viewport_;
    int opacity_ = 100;
    bool floating_ = false;
};

// Only the now-playing filename scrolls; no timer runs for a short title,
// a paused/stopped source, or an invisible widget.
// A shared line height and baseline keep the state glyph and scrolling
// filename aligned, including when the playback title uses a larger font.
int nowPlayingLineHeight(const QFontMetrics& metrics) {
    return qMax(11, qMax(metrics.lineSpacing(), metrics.height() + 2));
}

int nowPlayingBaseline(const QRect& rect, const QFontMetrics& metrics) {
    return rect.top() + (rect.height() - metrics.height()) / 2 + metrics.ascent();
}

// Small filled playback glyph, painted only when its state changes.
class NowPlayingStateLabel final : public QLabel {
public:
    explicit NowPlayingStateLabel(QWidget* parent = nullptr) : QLabel(parent) {}
    void setPlayingState(int state) {
        if (state_ == state) return;
        state_ = state;
        update();
    }
    QSize sizeHint() const override {
        const QSize hint = QLabel::sizeHint();
        return QSize(hint.width() + (text().isEmpty() ? 0 : 16), nowPlayingLineHeight(fontMetrics()));
    }
    QSize minimumSizeHint() const override { return sizeHint(); }
protected:
    void paintEvent(QPaintEvent*) override {
        if (text().isEmpty()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect r = contentsRect();
        const QFontMetrics metrics = fontMetrics();
        const int baseline = nowPlayingBaseline(r, metrics);
        const QRect ink = metrics.tightBoundingRect(text());
        const qreal centreY = ink.isEmpty() ? QRectF(r).center().y()
            : baseline + QRectF(ink).center().y();
        const qreal y = qBound(qreal(r.top()), centreY - 5.5,
                                qMax(qreal(r.top()), qreal(r.bottom() + 1) - 11.0));
        const qreal x = r.left() + 1.0;
        p.setPen(Qt::NoPen);
        p.setBrush(playbackInk());
        if (state_ == 1) {
            QPolygonF triangle;
            triangle << QPointF(x, y) << QPointF(x + 10, y + 5.5)
                     << QPointF(x, y + 11);
            p.drawPolygon(triangle);
        } else if (state_ == 2) {
            p.drawRect(QRectF(x + 1, y, 3, 11));
            p.drawRect(QRectF(x + 7, y, 3, 11));
        }
        p.setFont(font());
        p.setPen(playbackInk());
        p.drawText(r.left() + 16, baseline, text());
    }
private:
    int state_ = 0;
};

class NowPlayingLabel final : public QLabel {
public:
    explicit NowPlayingLabel(QWidget* parent = nullptr) : QLabel(parent) {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setTextFormat(Qt::PlainText);
        timer_.setSingleShot(true);
        connect(&timer_, &QTimer::timeout, this, [this]() { advance(); });
    }
    QSize sizeHint() const override { return QSize(0, nowPlayingLineHeight(fontMetrics())); }
    QSize minimumSizeHint() const override { return sizeHint(); }
    void setDisplay(const QString& filename, const QString& path, bool playing) {
        const bool changed = text() != filename || toolTip() != path;
        const bool stateChanged = playing_ != playing;
        if (!changed && !stateChanged) return;
        playing_ = playing;
        if (changed) {
            setText(filename);
            setToolTip(path);
            offset_ = 0;
        }
        if (changed || stateChanged) restart();
        update();
    }
    void suspend() { timer_.stop(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setClipRect(contentsRect());
        p.setFont(font());
        p.setPen(playbackInk());
        const QRect r = contentsRect();
        const QFontMetrics metrics = fontMetrics();
        const int baseline = nowPlayingBaseline(r, metrics);
        const int width = metrics.horizontalAdvance(text());
        p.drawText(r.left() - offset_, baseline, text());
        if (width > r.width())
            p.drawText(r.left() - offset_ + width + 32, baseline, text());
    }
    void resizeEvent(QResizeEvent* e) override {
        QLabel::resizeEvent(e);
        offset_ = 0;
        restart();
    }
    void showEvent(QShowEvent* e) override {
        QLabel::showEvent(e);
        restart();
    }
    void hideEvent(QHideEvent* e) override {
        timer_.stop();
        QLabel::hideEvent(e);
    }
private:
    int overflow() const { return qMax(0, fontMetrics().horizontalAdvance(text()) - contentsRect().width()); }
    int cycleWidth() const { return fontMetrics().horizontalAdvance(text()) + 32; }
    void restart() {
        timer_.stop();
        offset_ = overflow() > 0 ? offset_ % cycleWidth() : 0;
        if (playing_ && isVisible() && overflow() > 0)
            timer_.start(2000); // Hold the title before starting or resuming the continuous loop.
    }
    void advance() {
        if (!playing_ || !isVisible()) return;
        const int width = fontMetrics().horizontalAdvance(text());
        if (width <= contentsRect().width()) return;
        offset_ = (offset_ + 1) % (width + 32);
        update();
        timer_.start(33);
    }
    QTimer timer_;
    int offset_ = 0;
    bool playing_ = false;
};

class ItemDelegate : public QStyledItemDelegate {
public:
    ItemDelegate(const QFont& font, QObject* parent) : QStyledItemDelegate(parent), font_(font) {}
    void setPlaylistFont(const QFont& font) { font_ = font; }
    void setSearch(const QString& query, int row) { search_ = query; searchRow_ = row; }
private:
    QFont font_;
    QString search_;
    int searchRow_ = -1;
public:

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        const QFont rowFont = font_;
        s.setHeight(std::max(22, QFontMetrics(rowFont).height() + 3));
        // The row is drawn to fit whatever width the list has - the title is
        // elided, the duration kept - so it never asks for more. Reporting the
        // width of the full title is what made a long one hold the dock open.
        s.setWidth(0);
        return s;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const QPalette& pal = opt.palette;
        const bool missing = index.data(PlaylistModel::MissingRole).toBool();
        const bool current = index.data(PlaylistModel::CurrentRole).toBool();
        const QString duration = index.data(PlaylistModel::DurationRole).toString();
        const int number = index.row() + 1;

        painter->save();
        // A darker surface marks selection only, independently of playback.
        const bool selected = opt.state.testFlag(QStyle::State_Selected);
        if (selected)
            painter->fillRect(opt.rect, QColor(0, 0, 0, 45));
        QColor ink = pld::style::textSecondary(pal);
        const bool hostLight = lightPlaybackTheme();
        if (selected) ink = hostLight ? QColor("#202020")
                            : (pal.color(QPalette::Base).lightness() < 128
                                ? QColor(Qt::white) : pal.color(QPalette::Text));
        if (current) ink = playbackInk();
        QColor workInk = index.data(PlaylistModel::WorkInkRole).value<QColor>();
        if (workInk.isValid() && (!current || index.data(PlaylistModel::OwnColorRole).toBool())) {
            // Preserve contrast on both host themes; the hue is stable.
            workInk = QColor::fromHsl(workInk.hslHue() < 0 ? 0 : workInk.hslHue(),
                qMax(110, workInk.hslSaturation()), hostLight ? 86 : 185);
            ink = workInk;
        }
        if (missing) ink = pld::style::warning(pal);
        // Use the same live OBS palette as the floating title bar. The
        // delegate option palette can differ from the host theme.
        const bool lightNormal = !selected && !current && !missing && !workInk.isValid() &&
            hostLight;

        const QRect rowRect = opt.rect.adjusted(2, 0, -2, 0);

        // All three columns use the confirmed playlist typeface.
        // Reserve column widths, not artificial spacing between glyphs.
        QFont normal = font_;
        normal.setWeight(QFont::Normal);
        normal.setLetterSpacing(QFont::PercentageSpacing, 100);
        QFont emphasis = normal;
        emphasis.setWeight(QFont::DemiBold);
        const QFont& digits = current ? emphasis : normal;
        painter->setFont(digits);
        // Preserve the existing fractional-size correction. Reserve columns
        // in the unscaled row coordinates using BOTH weights, not the active
        // weight, so switching playback cannot move the neighbouring columns.
        const qreal requestedPx = digits.pointSizeF() * painter->device()->logicalDpiY() / 72.0;
        const auto opticalScale = [requestedPx](const QFont& font) {
            const int resolvedPx = QFontInfo(font).pixelSize();
            return requestedPx > 0.0 && resolvedPx > 0
                && qAbs(requestedPx - resolvedPx) <= 0.5 ? requestedPx / resolvedPx : 1.0;
        };
        const qreal scale = opticalScale(painter->font());
        painter->setClipRect(rowRect, Qt::IntersectClip);
        painter->translate(rowRect.topLeft());
        painter->scale(scale, scale);
        const QRectF r(0, 0, rowRect.width() / scale, rowRect.height() / scale);
        const QFontMetrics normalMetrics(normal);
        const QFontMetrics emphasisMetrics(emphasis);
        const QFontMetrics& fm = current ? emphasisMetrics : normalMetrics;
        const qreal normalScale = opticalScale(normal);
        const qreal emphasisScale = opticalScale(emphasis);
        const auto columnAdvance = [&](const QString& text) {
            return qMax(normalMetrics.horizontalAdvance(text) * normalScale,
                        emphasisMetrics.horizontalAdvance(text) * emphasisScale);
        };
        qreal digitWidth = 0;
        for (QChar ch : QStringLiteral("0123456789"))
            digitWidth = qMax(digitWidth, columnAdvance(QString(ch)));
        const int places = std::max(3, static_cast<int>(QString::number(index.model()->rowCount(index.parent())).size()));
        const QString num = QStringLiteral("%1.").arg(number, places, 10, QLatin1Char('0'));
        const qreal numW = (places * digitWidth + columnAdvance(QStringLiteral(".")) + 1) / scale;
        const QRectF numRect(r.left() + 1 / scale, r.top(), numW, r.height());
        painter->setPen(lightNormal ? QColor("#4a4a4a") : ink);
        painter->drawText(numRect, Qt::AlignRight | Qt::AlignVCenter, num);

        // Reserve the same duration column even while the duration is unknown.
        const qreal durW = (qMax(6 * digitWidth + 2 * columnAdvance(QStringLiteral(":")),
                                 columnAdvance(duration)) + 3) / scale;
        const QRectF durRect(r.right() - durW, r.top(), durW, r.height());
        painter->setPen(lightNormal ? QColor("#3a3a3a") : ink);
        painter->drawText(durRect, Qt::AlignRight | Qt::AlignVCenter, duration);
        painter->setPen(lightNormal ? QColor("#202020") : ink);

        // Title: preserve the beginning, never hide the middle.
        const qreal titleLeft = numRect.right() + 4 / scale;
        const QRectF titleRect(titleLeft, r.top(), qMax(qreal(0), durRect.left() - titleLeft - 3 / scale), r.height());
        const QString title = index.data(Qt::DisplayRole).toString();
        const QString shown = fm.elidedText(title, Qt::ElideRight, static_cast<int>(titleRect.width()));
        if (search_.isEmpty() || !title.contains(search_, Qt::CaseInsensitive)) {
            painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
        } else {
            painter->save();
            painter->setClipRect(titleRect, Qt::IntersectClip);
            // Keep selection/playback ink intact; only matching text gets a highlight.
            QTextLayout layout(shown, digits);
            QList<QTextLayout::FormatRange> formats;
            for (qsizetype pos = 0; (pos = shown.indexOf(search_, pos, Qt::CaseInsensitive)) >= 0;
                 pos += search_.size()) {
                QTextLayout::FormatRange range;
                range.start = static_cast<int>(pos);
                range.length = static_cast<int>(search_.size());
                if (index.row() == searchRow_) {
                    range.format.setBackground(QColor("#365e96"));
                    range.format.setForeground(QColor(Qt::white));
                } else {
                    range.format.setForeground(pld::style::accent(pal));
                }
                formats.append(range);
            }
            layout.setFormats(formats);
            layout.beginLayout();
            auto line = layout.createLine();
            if (line.isValid()) line.setLineWidth(titleRect.width());
            layout.endLayout();
            layout.draw(painter, QPointF(titleRect.left(), titleRect.top() + (titleRect.height() - fm.height()) / 2.0));
            painter->restore();
        }
        painter->restore();
    }
};

// A combo box sizes itself to its longest entry by default, so one long playlist
// or source name set the minimum width of the whole dock. Sized to a fixed
// number of characters instead, it shows what fits and elides the rest.
void keepComboNarrow(QComboBox* combo) {
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(8);
}

// Media files in a folder, sorted the way people read numbers.
QStringList mediaFilesIn(const QString& dir, bool recursive) {
    QStringList found;
    if (dir.isEmpty() || !QFileInfo::exists(dir)) return found;
    QDirIterator it(dir, QDir::Files | QDir::Readable,
                    recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    while (it.hasNext()) {
        const QString path = it.next();
        if (mediapath::isMediaFile(path.toStdString())) found << path;
    }
    std::sort(found.begin(), found.end(), [](const QString& a, const QString& b) {
        return mediapath::naturalLess(a.toStdString(), b.toStdString());
    });
    return found;
}
} // namespace

QString PlaylistDock::dockTitle() {
    return QString::fromUtf8(obs_module_text("PlaylistDeck"));
}

// The constructor runs during obs_module_load(), before any scene collection
// exists. Keep it to settings and UI only; source-, library- and hotkey-related
// setup happens in frontendLoaded().
PlaylistDock::PlaylistDock(QWidget* parent) : QWidget(parent) {
    setObjectName("obs-playlist-deck-widget");
    loadSettings();
    applyLocale();

    scanner_ = new MediaScanner(this);
    connect(scanner_, &MediaScanner::resultsReady, this, &PlaylistDock::onScanResults);
    updateChecker_ = new UpdateChecker(this);
    connect(updateChecker_, &UpdateChecker::resultReady, this, &PlaylistDock::onUpdateResult);

    watcher_ = new QFileSystemWatcher(this);
    connect(watcher_, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString&) { onWatchedFolderChanged(); });

    buildUi();

    controller_.setOnMediaEnded([this]() {
        const auto generation = controller_.bindingGeneration();
        QMetaObject::invokeMethod(this, [this, generation]() {
            if (!obsShutdown_ && generation == controller_.bindingGeneration()) onMediaEnded();
        }, Qt::QueuedConnection);
    });
    controller_.setOnMediaStarted([this]() {
        const auto generation = controller_.bindingGeneration();
        QMetaObject::invokeMethod(this, [this, generation]() {
            if (!obsShutdown_ && generation == controller_.bindingGeneration()) onMediaStarted();
        }, Qt::QueuedConnection);
    });
    controller_.setOnDeactivated([this]() {
        const auto generation = controller_.bindingGeneration();
        QMetaObject::invokeMethod(this, [this, generation]() {
            if (!obsShutdown_ && generation == controller_.bindingGeneration()) onSourceDeactivated();
        }, Qt::QueuedConnection);
    });
    controller_.setOnMuteChanged([this](bool muted) {
        const auto generation = controller_.bindingGeneration();
        QMetaObject::invokeMethod(this, [this, generation, muted]() {
            if (!obsShutdown_ && generation == controller_.bindingGeneration()) onMuteChanged(muted);
        }, Qt::QueuedConnection);
    });

    uiTimer_ = new QTimer(this);
    uiTimer_->setInterval(kTickMs);
    connect(uiTimer_, &QTimer::timeout, this, &PlaylistDock::onTick);
    uiTimer_->start();
    playbackRecordTimer_ = new QTimer(this);
    playbackRecordTimer_->setInterval(10000);
    connect(playbackRecordTimer_, &QTimer::timeout, this, [this]() { recordPlayback(); });
    playbackRecordTimer_->start();

    statusTimer_ = new QTimer(this);
    statusTimer_->setSingleShot(true);
    connect(statusTimer_, &QTimer::timeout, this, [this]() {
        if (status_) { status_->clear(); status_->hide(); }

    });

    // The library used to be written to disk on every rebuild — that is once per
    // added file, per probed duration, per reorder. Debounced, a burst costs one
    // write; shutdown() flushes whatever is still pending.
    libraryTimer_ = new QTimer(this);
    libraryTimer_->setSingleShot(true);
    libraryTimer_->setInterval(kLibraryDebounceMs);
    connect(libraryTimer_, &QTimer::timeout, this, [this]() { saveLibraryNow(); });

    // A file copied into a watched folder appears the moment it is created and
    // grows for as long as the copy takes. Waiting a moment before looking is
    // the difference between adding a clip and adding a broken one.
    watchTimer_ = new QTimer(this);
    watchTimer_->setSingleShot(true);
    watchTimer_->setInterval(kWatchDebounceMs);
    connect(watchTimer_, &QTimer::timeout, this, [this]() { scanWatchFolder(); });
}

void PlaylistDock::setupFloatingAppearance() {
    // OBS retains ownership of the dock and its registration. Customize only
    // the floating title bar; restore OBS's original bar when docked.
    if (auto* dock = qobject_cast<QDockWidget*>(parentWidget())) {
        // Set before OBS restores its saved floating state / creates the native window.
        dock->setAttribute(Qt::WA_TranslucentBackground, true);
        dock->installEventFilter(this);
        const QPointer<QWidget> original(dock->titleBarWidget());
        const QString originalDockStyle = dock->styleSheet();
        auto* bar = new QWidget(dock);
        bar->setObjectName("pldFloatingTitle");
        bar->setFixedHeight(32); // measured R87 33 device px; +8 logical px at 125% targets 43
        bar->setAttribute(Qt::WA_StyledBackground);
        bar->setStyleSheet(floatingTitleSheet(QApplication::palette()));
        floatingTitleBar_ = bar;
        auto* row = new QHBoxLayout(bar);
        row->setContentsMargins(9, 0, 2, 0);
        row->setSpacing(4);
        auto* title = new QLabel(dock->windowTitle(), bar);
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        title->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
        title->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        // The Latin title has a lower optical ink centre than Japanese status
        // text in the reference capture; shift its contents up 1 logical px.
        title->setContentsMargins(0, 0, 0, 2);
        row->addWidget(title, 0, Qt::AlignVCenter);
        // The profile expands in right-aligned status mode, but starts at
        // the same position as in adjacent mode.
        row->addSpacing(qMax(0, kTitleProfileGap - row->spacing()));
        streamProfile_ = new StreamProfileLabel(bar);
        streamProfile_->setStyleSheet(QStringLiteral("QLabel { font-size:14px; font-weight:600; background:transparent; }"));
        row->addWidget(streamProfile_.data(), 1, Qt::AlignVCenter);
        auto* indicator = new QWidget(bar);
        auto* indicatorRow = new QHBoxLayout(indicator);
        indicatorRow->setContentsMargins(0, 0, 0, 0);
        indicatorRow->setSpacing(4);
        streamDot_ = new StreamStatusDot(indicator);
        streamDot_->setFixedWidth(10);
        streamDot_->setAlignment(Qt::AlignCenter);
        streamLabel_ = new QLabel(indicator);
        streamLabel_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        static_cast<StreamStatusDot*>(streamDot_.data())->setReference(streamLabel_.data());
        for (auto* label : {streamDot_.data(), streamLabel_.data()}) {
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
            label->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
            label->setStyleSheet(QStringLiteral("QLabel { font-size:14px; font-weight:600; background:transparent; }"));
            indicatorRow->addWidget(label, 0, Qt::AlignVCenter);
        }
        indicator->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addSpacing(0); // Adjustable profile-to-status gap.
        row->addWidget(indicator, 0, Qt::AlignVCenter);
        // In adjacent mode the free space follows status, not the profile.
        streamStatusSpacer_ = new QWidget(bar);
        streamStatusSpacer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        streamStatusSpacer_->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(streamStatusSpacer_.data(), 1);
        streamStatusSpacer_->hide();
        const int statusGap = 8; // logical pixels; keep the original right-side gap
        row->addSpacing(qMax(0, statusGap - row->spacing()));
#ifdef Q_OS_WIN
        auto* minimize = new FloatingCaptionButton(FloatingCaptionButton::Glyph::Minimize, bar);
        floatingMinimizeButton_ = minimize;
        minimize->setEnabled(false);
        row->addWidget(minimize, 0, Qt::AlignVCenter);
        connect(minimize, &QPushButton::clicked, this, [this, dock]() {
            if (!obsShutdown_ && dock->isFloating() && dock->isWindow() &&
                syncIndependentFloatingWindow())
                dock->showMinimized();
        });
#endif
        auto* close = new FloatingCaptionButton(FloatingCaptionButton::Glyph::Close, bar);
        close->setVisible(dock->features().testFlag(QDockWidget::DockWidgetClosable));
        row->addWidget(close, 0, Qt::AlignVCenter);
        connect(close, &QPushButton::clicked, dock, &QWidget::close);
        connect(dock, &QDockWidget::windowTitleChanged, title, &QLabel::setText);
        connect(dock, &QDockWidget::featuresChanged, close, [close](QDockWidget::DockWidgetFeatures features) {
            close->setVisible(features.testFlag(QDockWidget::DockWidgetClosable));
        });
        applyStreamStatusPlacement();
        bar->hide();
        const auto sync = [this, dock, bar, original, originalDockStyle]() {
            if (obsShutdown_) return;
            if (dock->isFloating() && dock->isWindow()) {
                if (dock->titleBarWidget() != bar) dock->setTitleBarWidget(bar);
                dock->setStyleSheet(originalDockStyle + QStringLiteral("\nQDockWidget { border:0; border-radius:0px; padding:0; background:transparent; } QDockWidget::title { border:0; border-radius:0px; padding:0; margin:0; background:transparent; }"));
            } else {
                if (dock->titleBarWidget() == bar) dock->setTitleBarWidget(original.data());
                dock->setStyleSheet(originalDockStyle);
            }
#ifdef Q_OS_WIN
            if (dock->isFloating() && dock->isWindow()) {
                SetPropW(reinterpret_cast<HWND>(dock->winId()), kDeckSnapProperty, reinterpret_cast<HANDLE>(1));
                syncIndependentFloatingWindow();
            }
#endif
            if (!(dock->isFloating() && dock->isWindow())) clearResizeHover();
            dock->setAttribute(Qt::WA_Hover, dock->isFloating() && dock->isWindow());
            applyPlaylistBackground();
        };
        connect(dock, &QDockWidget::topLevelChanged, this, [this, sync](bool) {
            QTimer::singleShot(0, this, sync);
        });
        sync();
    }
}

bool PlaylistDock::syncIndependentFloatingWindow() {
#ifdef Q_OS_WIN
    if (obsShutdown_ || floatingWindowSyncing_) return false;
    auto* dock = qobject_cast<QDockWidget*>(parentWidget());
    if (!dock || !dock->isFloating() || !dock->isWindow() || !floatingTitleBar_ ||
        dock->titleBarWidget() != floatingTitleBar_.data()) return false;
    const QScopedValueRollback<bool> guard(floatingWindowSyncing_, true);
    const bool ready = configureIndependentDeckWindow(dock);
    if (floatingMinimizeButton_) floatingMinimizeButton_->setEnabled(ready);
    if (dock->windowHandle())
        SetPropW(reinterpret_cast<HWND>(dock->winId()), kDeckSnapProperty, reinterpret_cast<HANDLE>(1));
    return ready;
#else
    return false;
#endif
}

bool PlaylistDock::floatingDeckMinimized() const {
    const auto* dock = qobject_cast<QDockWidget*>(parentWidget());
    if (!dock || !dock->isFloating() || !dock->isWindow() || dock->isHidden()) return false;
#ifdef Q_OS_WIN
    if (dock->internalWinId() && IsIconic(reinterpret_cast<HWND>(dock->internalWinId()))) return true;
#endif
    return dock->isMinimized();
}

void PlaylistDock::applyStreamStatusPlacement() {
    if (!floatingTitleBar_ || !streamProfile_ || !streamStatusSpacer_) return;
    auto* row = qobject_cast<QHBoxLayout*>(floatingTitleBar_->layout());
    if (!row) return;
    const bool adjacent = settings_.streamStatusByProfile;
    // Keep the title-to-profile gap identical in both modes.
    if (row->count() > 3) {
        if (auto* gap = row->itemAt(1)->spacerItem())
            gap->changeSize(qMax(0, kTitleProfileGap - row->spacing()), 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
        if (auto* gap = row->itemAt(3)->spacerItem())
            gap->changeSize(adjacent ? 6 : 0, 0, QSizePolicy::Fixed, QSizePolicy::Minimum);
    }
    static_cast<StreamProfileLabel*>(streamProfile_.data())->setAdjacentStatus(adjacent);
    row->setStretchFactor(streamProfile_.data(), adjacent ? 0 : 1);
    row->setStretchFactor(streamStatusSpacer_.data(), adjacent ? 1 : 0);
    streamStatusSpacer_->setVisible(adjacent);
    row->invalidate();
}

void PlaylistDock::applyPlaylistBackground() {
    if (!content_ || !list_) return;
    auto* dock = qobject_cast<QDockWidget*>(parentWidget());
    const bool floating = dock && dock->isFloating() && dock->isWindow();
    auto* root = static_cast<PlaylistAlphaRoot*>(content_);
    auto* viewport = list_->viewport();
    // Only the viewport background is transparent: no opacity effect is
    // applied to the list widget or to the dock window itself.
    if (floating) {
        list_->setStyleSheet(QStringLiteral("#pldList { background:transparent; } QToolTip { background-color:#F8F8F8; color:#404040; border:1px solid #B0B0B0; }"));
        viewport->setAutoFillBackground(false);
        viewport->setAttribute(Qt::WA_OpaquePaintEvent, false);
        list_->setAttribute(Qt::WA_OpaquePaintEvent, false);
    } else {
        list_->setStyleSheet(QStringLiteral("QToolTip { background-color:#F8F8F8; color:#404040; border:1px solid #B0B0B0; }"));
        viewport->setAutoFillBackground(true);
    }
    if (auto* col = qobject_cast<QVBoxLayout*>(root->layout()))
        col->setContentsMargins(4, floating ? 6 : 4, 4, 4);
    if (auto* upper = root->findChild<QVBoxLayout*>(QStringLiteral("pldUpperStack")))
        upper->setSpacing(floating ? 1 : 3);
    root->setListBackground(viewport, settings_.floatingOpacity, floating);
    viewport->update();
}

// Reuse the existing visible-dock tick. No new timer, thread or network request.
void PlaylistDock::streamingEvent(bool starting, bool started) {
    if (obsShutdown_) return;
    streamStarting_ = starting;
    streamStarted_ = started;
    refreshStreamStatus();
}

void PlaylistDock::refreshStreamStatus(bool tick) {
    if (obsShutdown_ || !streamReady_ || !streamDot_ || !streamLabel_) return;
    int state = streamStarting_ ? 2 : streamStarted_ ? 1 : 0;
    if (streamStarted_) {
        if (auto* output = obs_frontend_get_streaming_output()) {
            if (obs_output_reconnecting(output)) state = 3;
            obs_output_release(output);
        }
    }
    const bool changed = state != streamStatus_;
    if (changed) {
        streamStatus_ = state;
        streamDotLit_ = true;
        const QString text = state == 3 ? T("Stream.Reconnecting") :
                             state == 2 ? T("Stream.Connecting") :
                             state == 1 ? T("Stream.Live") : T("Stream.Offline");
        const bool dark = floatingTitleBackground(QApplication::palette()).lightness() < 128;
        const QString color = state == 3 ? (dark ? QStringLiteral("#ef4444") : QStringLiteral("#b42318")) :
                              state == 2 ? (dark ? QStringLiteral("#eab308") : QStringLiteral("#805600")) :
                              state == 1 ? (dark ? QStringLiteral("#49E781") : QStringLiteral("#009B3A")) :
                                           (dark ? QStringLiteral("#b0b0b0") : QStringLiteral("#555555"));
        const QString style = QStringLiteral("QLabel { color:%1; font-size:14px; font-weight:600; background:transparent; }").arg(color);
        streamLabel_->setStyleSheet(style);
        streamDot_->setStyleSheet(style);
        static_cast<StreamStatusDot*>(streamDot_.data())->setInk(QColor(color));
        streamLabel_->setText(text);
        const QFontMetrics metrics(streamLabel_->font());
        streamLabel_->setFixedWidth(metrics.horizontalAdvance(text) + 2);
    } else if (tick && state >= 2 && streamDot_->isVisible()) {
        streamDotLit_ = !streamDotLit_;
    } else {
        return;
    }
    streamDot_->setText(streamDotLit_ ? QStringLiteral("\u25cf") : QString());
    streamDot_->update();
}

void PlaylistDock::refreshStreamProfile() {
    if (obsShutdown_ || !streamReady_ || !streamProfile_) return;
    char* raw = obs_frontend_get_current_profile();
    QString name = raw ? QString::fromUtf8(raw) : QString();
    bfree(raw);
    if (name == QStringLiteral("\u30b3\u30ca\u30f3\uff12") || name == QStringLiteral("\u30b3\u30ca\u30f32"))
        name = QStringLiteral("\u30b3\u30ca\u30f3");
    static_cast<StreamProfileLabel*>(streamProfile_.data())->setProfileName(name);
}

void PlaylistDock::frontendLoaded() {
    streamReady_ = true;
    refreshStreamProfile();
    streamStarted_ = obs_frontend_streaming_active();
    refreshStreamStatus();
    refreshSources();
    loadLibrary();
    // The bound media source persists its previous file across OBS restarts; if
    // no playlist item is loaded, clear it so sending the source to Program does
    // not replay the clip from before the last shutdown.
    clearStalePluginFile();
    registerHotkeys();
    // Defer the request so the asynchronous reply lands on a settled event loop.
    QTimer::singleShot(0, this, [this]() {
        if (updateChecker_) updateChecker_->check(false);
    });
}

PlaylistDock::~PlaylistDock() {
    // Most obs cleanup happens in shutdown() (called on EXIT). Guard against the
    // case where the dtor runs without a prior shutdown.
    if (!obsShutdown_) shutdown();
}

void PlaylistDock::shutdown() {
    if (obsShutdown_) return;
    recordPlayback(true);
    if (playbackRecordTimer_) playbackRecordTimer_->stop();
    obsShutdown_ = true;
    if (uiTimer_) uiTimer_->stop();
    if (statusTimer_) statusTimer_->stop();
    if (watchTimer_) watchTimer_->stop();
    if (watcher_) {
        const auto watched = watcher_->directories();
        if (!watched.isEmpty()) watcher_->removePaths(watched);
    }
    engine_.cancelStage();
    engine_.cancelQueuedNext();
    stagePauseWanted_ = false;
    clearResizeHover();
    if (seekPreview_) { seekPreview_->cancel(); seekPreview_->clearChapters(); }
    if (nowTitle_) static_cast<NowPlayingLabel*>(nowTitle_)->suspend();
    saveSettings();
    restoreTransition(); // never leave OBS on a transition this plugin chose
    // Flush a debounced write rather than losing the last edits, and keep one
    // backup of how the library looked at the end of the show.
    if (libraryTimer_) libraryTimer_->stop();
    commitToLibrary();
    if (store_.saveLibrary(library_.entries(), library_.activeIndex()))
        store_.backupLibrary(/*force=*/true);
    else
        blog(LOG_ERROR, "[obs-playlist-deck] library save failed during shutdown");
    unregisterHotkeys();
    controller_.unbind();
    controller_.setOnMediaEnded(nullptr);
    controller_.setOnMediaStarted(nullptr);
    controller_.setOnDeactivated(nullptr);
    controller_.setOnMuteChanged(nullptr);
    // Stop the worker threads while there is still an event loop to stop them
    // with, and wait: a thread still running into OBS's teardown is the crash
    // this replaced.
    if (scanner_) scanner_->shutdown();
    if (updateChecker_) updateChecker_->shutdown();
}

void PlaylistDock::releaseSource() {
    sceneResume_.reset();
    recordPlayback(true);
    if (seekPreview_) { seekPreview_->cancel(); seekPreview_->clearChapters(); }
    engine_.cancelQueuedNext();
    engine_.cancelStage(); // a staged clip must not outlive the source it was for
    stagePauseWanted_ = false;
    // Keep the user's choice across the collection swap so it is restored when
    // they switch back to the collection that owns this source.
    if (controller_.isBound()) settings_.source = QString::fromStdString(controller_.boundName());
    controller_.unbind();
    snapshotStatus();
}

void PlaylistDock::clearStalePluginFile() {
    if (!controller_.isBound() || playlist_.currentIndex() >= 0) return;
    const std::string current = controller_.currentFile();
    if (current.empty()) return;
    // Only wipe a file this plugin loaded from the playlist. Anything else was
    // configured by the user in OBS itself, and emptying it would silently
    // destroy their scene setup.
    for (const auto& it : playlist_.items()) {
        if (it.path == current) {
            controller_.clearFile();
            return;
        }
    }
}

// ---- Icons ---------------------------------------------------------------

QIcon PlaylistDock::tintedIcon(const QString& resource, int logical, bool active, const QColor& customColor) const {
    const QColor c = customColor.isValid() ? customColor :
        (active || (resource.startsWith(QStringLiteral("<svg")) && resource.contains(QStringLiteral("data-active")))
        ? pld::style::accent(palette()) : palette().color(QPalette::ButtonText));
    // Rasterizing an SVG twice per button is not free, and a theme switch
    // re-tints every one of them: cache by resource and ink colour.
    if (logical <= 0) logical = kIconPx;
    const qreal dpr = devicePixelRatioF();
    const QString key = resource + QLatin1Char('|') + c.name(QColor::HexArgb) + QLatin1Char('|') + QString::number(logical) + QLatin1Char('|') + QString::number(dpr);
    auto cached = iconCache_.constFind(key);
    if (cached != iconCache_.constEnd()) return cached.value();

    QSvgRenderer renderer;
    if (resource.startsWith(QStringLiteral("<svg"))) renderer.load(resource.toUtf8());
    else renderer.load(resource);

    QPixmap pm(static_cast<int>(logical * dpr), static_cast<int>(logical * dpr));
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        if (isLoopModeIcon(resource)) {
            // The Loop art is 17 logical px, but its QIcon canvas is the full
            // 28px button cell. Keeping the artwork inside this larger canvas
            // prevents the left-shift from clipping its first arrowhead.
            const qreal inset = (logical - kLoopArtworkPx) / 2.0;
            const qreal x = inset + toolbarOpticalOffsetX(resource);
            const QRectF target(x * dpr, inset * dpr,
                                kLoopArtworkPx * dpr, kLoopArtworkPx * dpr);
            renderer.render(&p, target);
        } else if (logical == kButtonPx && isPaddedActionIcon(resource)) {
            // Only the toolbar requests a full-cell canvas. Preserve the
            // original R58 raster size (settings 16, search 20).
            const int artwork = static_cast<int>(toolbarIconSize(resource) * dpr);
            const qreal inset = (pm.width() - artwork) / 2.0;
            // R58 measured bbox offsets at 125%: settings +2, search +2.5.
            const qreal shift = resource.endsWith(QStringLiteral("/settings.svg")) ? -1.6 : -2.0;
            renderer.render(&p, QRectF(inset + shift * dpr, inset, artwork, artwork));
        } else {
            const int opticalOffsetX = toolbarOpticalOffsetX(resource);
            if (opticalOffsetX != 0)
                p.translate(opticalOffsetX * dpr, 0);
            renderer.render(&p);
        }
    }
    {
        QPainter p(&pm);
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(pm.rect(), c);
    }
    pm.setDevicePixelRatio(dpr);
    const QIcon icon(pm);
    // Bound theme/DPI variants; existing buttons retain their own QIcon copies.
    if (iconCache_.size() >= 256) iconCache_.clear();
    iconCache_.insert(key, icon);
    return icon;
}

void PlaylistDock::retintIcons() {
    lastTransportState_ = -1; // force the transport glyph to be re-tinted too
    lastMuteState_ = -1;
    iconCache_.clear();
    // OBS 31 switches theme without restarting. Icons tinted once at build time
    // stayed dark-on-dark (or light-on-light) from that moment on.
    for (const auto& entry : iconButtons_) {
        if (!entry.first) continue;
        entry.first->setIcon(tintedIcon(entry.second, entry.first->iconSize().width(),
            entry.first->property("pldMomentary").toBool() && entry.first->isDown()));
    }
    updateTransportIcons();
    updateMuteButton();
    if (endCombo_) {
        // Re-render the selected mode after a theme change without changing playback.
        for (const auto& entry : iconButtons_) {
            if (!entry.first || !entry.first->property("pldEndMode").isValid()) continue;
            const bool active = entry.first->property("pldEndMode").toInt() == endCombo_->currentData().toInt();
            QString svg = entry.second;
            if (active) svg.replace(QStringLiteral("<svg "), QStringLiteral("<svg data-active=\"1\" "));
            entry.first->setIcon(tintedIcon(svg, entry.first->iconSize().width()));
        }
    }
}

void PlaylistDock::applyTheme() {
    if (obsShutdown_ || !content_) return;
    content_->setStyleSheet(pld::style::sheet(palette()));
    // Explicit label palette roles do not follow inherited theme changes.
    for (auto* label : content_->findChildren<QLabel*>()) {
        if (!label->property("pldSecondaryThemeLabel").toBool()) continue;
        QPalette pal = label->palette();
        pal.setColor(QPalette::WindowText, pld::style::textSecondary(palette()));
        label->setPalette(pal);
    }
    if (updateLink_) {
        QPalette pal = updateLink_->palette();
        pal.setColor(QPalette::WindowText, palette().color(QPalette::Link));
        updateLink_->setPalette(pal);
    }
    applyPlaylistBackground();
    retintIcons();
    // Row colours are computed during painting; no model reset, library save,
    // playback update or scan is needed just to change appearance.
    if (list_) list_->viewport()->update();
    updateTotals();
    if (nowTitle_) nowTitle_->update();
    if (nowState_) nowState_->update();
}

void PlaylistDock::themeChanged() {
    if (obsShutdown_ || !content_) return;
    applyTheme();
    updateNowPlayingTitle();
    if (floatingTitleBar_) {
        floatingTitleBar_->setStyleSheet(floatingTitleSheet(QApplication::palette()));
        if (auto* dock = qobject_cast<QDockWidget*>(parentWidget())) dock->update();
    }
    streamStatus_ = -1; // refresh semantic status colours without touching playback
    refreshStreamStatus();
}

void PlaylistDock::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    // OBS emits its frontend event after BOTH palette and QSS have settled.
    // Avoid repeated intermediate rebuilds from Qt's palette/style events.
}

void PlaylistDock::clearResizeHover() {
    if (resizeHoverWidget_) {
        if (resizeHoverHadCursor_) resizeHoverWidget_->setCursor(resizeHoverOldCursor_);
        else resizeHoverWidget_->unsetCursor();
    }
    resizeHoverWidget_.clear();
}

bool PlaylistDock::eventFilter(QObject* watched, QEvent* event) {
#ifdef Q_OS_WIN
    // Qt may recreate the platform handle on undock or screen changes.
    // Reapply only once per actual show/handle event, never poll other windows.
    if (!obsShutdown_ && watched == parentWidget()) {
        if (!floatingWindowSyncing_ && !floatingWindowSyncPending_ &&
            (event->type() == QEvent::WinIdChange || event->type() == QEvent::Show)) {
            floatingWindowSyncPending_ = true;
            QTimer::singleShot(0, this, [this]() {
                floatingWindowSyncPending_ = false;
                syncIndependentFloatingWindow();
            });
        }
        if (event->type() == QEvent::WindowStateChange && floatingDeckMinimized() &&
            uiTimer_ && !uiTimer_->isActive())
            uiTimer_->start();
    }
#endif
    // Non-list controls accept external media as an append, never an internal move.
    if (content_ && !obsShutdown_ &&
        (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove ||
         event->type() == QEvent::Drop)) {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget && widget->property("pldAppendDrop").toBool() &&
            (widget == content_ || content_->isAncestorOf(widget))) {
            auto* drop = static_cast<QDropEvent*>(event);
            QStringList paths;
            if (drop->mimeData()->hasUrls() && (drop->possibleActions() & Qt::CopyAction)) {
                for (const auto& url : drop->mimeData()->urls()) {
                    if (!url.isLocalFile()) continue;
                    const QString path = url.toLocalFile();
                    if (mediapath::isMediaFile(path.toStdString()) || QFileInfo(path).isDir())
                        paths << path;
                }
            }
            if (!paths.isEmpty()) {
                drop->setDropAction(Qt::CopyAction);
                drop->accept();
                if (event->type() == QEvent::Drop)
                    onFilesDropped(paths, playlist_.size());
                return true;
            }
        }
    }
    // Only the focused playlist handles entry clipboard shortcuts. Text fields
    // (including search) keep their normal native copy and paste behavior.
    if (list_ && watched == list_ && list_->hasFocus() && !obsShutdown_ &&
        (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto* key = static_cast<QKeyEvent*>(event);
        const bool copy = key->matches(QKeySequence::Copy);
        const bool paste = key->matches(QKeySequence::Paste);
        if (copy || paste) {
            event->accept();
            if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
                if (copy) copyPlaylistItems(-1);
                else pastePlaylistItems();
            }
            return true;
        }
    }
    // A right click on the mute button controls only the program output.
    // Consume both mouse events so no left-click toggle or menu is generated.
    if (muteBtn_ && watched == muteBtn_ && !obsShutdown_) {
        if (event->type() == QEvent::MouseButtonPress ||
            event->type() == QEvent::MouseButtonDblClick ||
            event->type() == QEvent::MouseButtonRelease) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::RightButton) {
                if (event->type() == QEvent::MouseButtonRelease &&
                    muteBtn_->isEnabled() && muteBtn_->rect().contains(mouse->position().toPoint()))
                    onToggleMute();
                return true;
            }
        }
        if (event->type() == QEvent::ContextMenu) return true;
    }
    // QDockWidget already owns resizing. Its cursor is set on the dock,
    // but a child with an explicit cursor can mask it. Correct only the
    // visible child cursor in the same edge range as Qt's resize handler.
    if (!obsShutdown_ && watched == parentWidget()) {
        auto* dock = qobject_cast<QDockWidget*>(watched);
        if (event->type() == QEvent::HoverLeave || event->type() == QEvent::Leave ||
            event->type() == QEvent::Hide || event->type() == QEvent::WindowDeactivate) {
            clearResizeHover();
        } else if (dock && (event->type() == QEvent::HoverMove || event->type() == QEvent::HoverEnter) &&
                   dock->isFloating() && dock->isWindow() && !dock->isMaximized() &&
                   !dock->isMinimized() && !QApplication::activePopupWidget() &&
                   QApplication::mouseButtons() == Qt::NoButton) {
            const QPoint p = dock->mapFromGlobal(QCursor::pos());
            constexpr int range = 4;
            const bool horizontal = dock->minimumWidth() < dock->maximumWidth();
            const bool vertical = dock->minimumHeight() < dock->maximumHeight();
            const bool l = horizontal && p.x() <= range;
            const bool r = horizontal && p.x() >= dock->width() - range;
            const bool t = vertical && p.y() <= range;
            const bool b = vertical && p.y() >= dock->height() - range;
            Qt::CursorShape shape = Qt::ArrowCursor;
            if (dock->rect().contains(p)) {
                if ((l && t) || (r && b)) shape = Qt::SizeFDiagCursor;
                else if ((r && t) || (l && b)) shape = Qt::SizeBDiagCursor;
                else if (l || r) shape = Qt::SizeHorCursor;
                else if (t || b) shape = Qt::SizeVerCursor;
            }
            QWidget* target = shape == Qt::ArrowCursor ? nullptr : dock->childAt(p);
            if (target != resizeHoverWidget_.data()) {
                clearResizeHover();
                if (target) {
                    resizeHoverWidget_ = target;
                    resizeHoverHadCursor_ = target->testAttribute(Qt::WA_SetCursor);
                    resizeHoverOldCursor_ = target->cursor();
                }
            }
            if (target && (!target->testAttribute(Qt::WA_SetCursor) || target->cursor().shape() != shape))
                target->setCursor(shape);
        }
    }
    // No background enumeration: only react to interactive floating-dock geometry.
    if (!obsShutdown_ && !snappingDock_ && watched == parentWidget() &&
        (event->type() == QEvent::Move || event->type() == QEvent::Resize) &&
        (QApplication::mouseButtons() & Qt::LeftButton)) {
        auto* dock = qobject_cast<QDockWidget*>(watched);
        if (dock && dock->isFloating() && dock->isWindow() && dock->isVisible()) {
            const QRect f = dock->frameGeometry();
            const QPoint cursor = QCursor::pos();
            const bool resizing = event->type() == QEvent::Resize;
            struct Target { QRect rect; bool screen; };
            QList<Target> targets;
            if (auto* screen = QGuiApplication::screenAt(cursor))
                targets.append(Target{screen->availableGeometry(), true});
            for (auto* w : QApplication::topLevelWidgets()) {
                if (targets.size() >= 64) break;
                if (w != dock && w->isVisible() && !w->isMinimized() &&
                    (w->windowType() == Qt::Window || w->windowType() == Qt::Tool) &&
                    !dock->isAncestorOf(w)) targets.append(Target{w->frameGeometry(), false});
            }
#ifdef Q_OS_WIN
            const HWND self = reinterpret_cast<HWND>(dock->winId());
            SetPropW(self, kDeckSnapProperty, reinterpret_cast<HANDLE>(1));
            RECT nativeSelf{};
            if (GetWindowRect(self, &nativeSelf)) {
                DeckSnapWindows windows{self};
                EnumWindows(collectDeckSnapWindows, reinterpret_cast<LPARAM>(&windows));
                const qreal scale = dock->devicePixelRatioF();
                if (scale > 0) for (const RECT& r : windows.rects) {
                    const int x = f.x() + qRound((r.left-nativeSelf.left)/scale);
                    const int y = f.y() + qRound((r.top-nativeSelf.top)/scale);
                    const int right = f.x() + qRound((r.right-nativeSelf.left)/scale);
                    const int bottom = f.y() + qRound((r.bottom-nativeSelf.top)/scale);
                    targets.append(Target{QRect(x,y,right-x,bottom-y), false});
                }
            }
#endif
            constexpr int acquire = 6, release = 12;
            const int l=f.left(), r=f.right()+1, t=f.top(), b=f.bottom()+1;
            const bool useL=!resizing || (qAbs(cursor.x()-l)<=20 && qAbs(cursor.x()-l)<qAbs(cursor.x()-r));
            const bool useR=!resizing || (!useL && qAbs(cursor.x()-r)<=20);
            const bool useT=!resizing || (qAbs(cursor.y()-t)<=20 && qAbs(cursor.y()-t)<qAbs(cursor.y()-b));
            const bool useB=!resizing || (!useT && qAbs(cursor.y()-b)<=20);
            // Retain an existing edge until the raw proposal is beyond the
            // release distance; clear after a pause or a changed operation.
            if (!snapTick_.isValid() || snapTick_.elapsed()>350 || snapResize_!=resizing) {
                snapSideX_=snapSideY_=0;
            }
            snapTick_.restart();
            snapResize_=resizing;
            struct Choice { int delta=0, side=0, edge=0, score=1000; };
            Choice x,y;
            auto offer = [&](Choice& c,int from,int to,int side,bool adjacent,int oldSide,int oldEdge) {
                const int d=to-from;
                const bool locked=side==oldSide && to==oldEdge;
                if (qAbs(d)>(locked?release:acquire)) return;
                const int score=(locked?0:100)+qAbs(d)*2+(adjacent?0:1);
                if(score<c.score) c=Choice{d,side,to,score};
            };
            for(const auto& target:targets) {
                const QRect a=target.rect;
                const int al=a.left(), ar=a.right()+1, at=a.top(), ab=a.bottom()+1;
                // Require real overlap for contact; allow near-corner alignment
                // only when the perpendicular edges are already close.
                const int overlapY=qMin(b,ab)-qMax(t,at);
                const int overlapX=qMin(r,ar)-qMax(l,al);
                if(target.screen || overlapY>0 || qAbs(b-at)<=acquire || qAbs(t-ab)<=acquire) {
                    if(useL) {
                        offer(x,l,target.screen?al:ar,-1,true,snapSideX_,snapEdgeX_);
                        if(!target.screen) offer(x,l,al,-1,false,snapSideX_,snapEdgeX_);
                    }
                    if(useR) {
                        offer(x,r,target.screen?ar:al,1,true,snapSideX_,snapEdgeX_);
                        if(!target.screen) offer(x,r,ar,1,false,snapSideX_,snapEdgeX_);
                    }
                }
                if(target.screen || overlapX>0 || qAbs(r-al)<=acquire || qAbs(l-ar)<=acquire) {
                    if(useT) {
                        offer(y,t,target.screen?at:ab,-1,true,snapSideY_,snapEdgeY_);
                        if(!target.screen) offer(y,t,at,-1,false,snapSideY_,snapEdgeY_);
                    }
                    if(useB) {
                        offer(y,b,target.screen?ab:at,1,true,snapSideY_,snapEdgeY_);
                        if(!target.screen) offer(y,b,ab,1,false,snapSideY_,snapEdgeY_);
                    }
                }
            }
            snapSideX_=x.side; snapEdgeX_=x.edge;
            snapSideY_=y.side; snapEdgeY_=y.edge;
            if(x.delta || y.delta) {
                snappingDock_=true;
                if(!resizing) dock->move(dock->pos()+QPoint(x.delta,y.delta));
                else {
                    QRect g=dock->geometry();
                    if(x.side<0) g.setLeft(g.left()+x.delta); else if(x.side>0) g.setRight(g.right()+x.delta);
                    if(y.side<0) g.setTop(g.top()+y.delta); else if(y.side>0) g.setBottom(g.bottom()+y.delta);
                    if(g.width()>=dock->minimumWidth() && g.height()>=dock->minimumHeight() &&
                       g.width()<=dock->maximumWidth() && g.height()<=dock->maximumHeight())
                        dock->setGeometry(g);
                }
                snappingDock_=false;
            }
        }
    }
    if (watched == parentWidget() && (event->type() == QEvent::Hide ||
        event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::WindowDeactivate)) {
        snapSideX_=snapSideY_=0;
        snapTick_.invalidate();
    }
    // The translucent dock can expose the desktop in the pixels between its
    // custom title and content widgets. Paint only that uncovered region;
    // never paint underneath the list viewport or intercept input events.
    if (watched == parentWidget() && event->type() == QEvent::Paint) {
        auto* dock = qobject_cast<QDockWidget*>(watched);
        if (dock && dock->isFloating() && dock->isWindow() && dock->titleBarWidget() &&
            dock->titleBarWidget()->objectName() == QStringLiteral("pldFloatingTitle")) {
            QRegion uncovered(dock->rect());
            if (auto* body = dock->widget())
                uncovered -= QRegion(QRect(body->mapTo(dock, QPoint(0, 0)), body->size()));
            auto* bar = dock->titleBarWidget();
            uncovered -= QRegion(QRect(bar->mapTo(dock, QPoint(0, 0)), bar->size()));
            QPainter painter(dock);
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.setClipRegion(uncovered.intersected(static_cast<QPaintEvent*>(event)->region()));
            painter.fillRect(dock->rect(), floatingTitleBackground(QApplication::palette()));
            return true;
        }
    }
    if (watched == updateLink_ && event->type() == QEvent::MouseButtonRelease) {
        QDesktopServices::openUrl(QUrl(QString::fromUtf8(kReleasesUrl)));
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void PlaylistDock::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    // The 500 ms tick used to run for the entire OBS session even with the dock
    // closed, polling the source and repainting widgets nobody could see.
    if (uiTimer_) uiTimer_->start();
    onTick();
}

void PlaylistDock::hideEvent(QHideEvent* event) {
    if (seekPreview_) { seekPreview_->cancel(); if (!settings_.chapterAutoSkip) seekPreview_->clearChapters(); }
    QWidget::hideEvent(event);
    if (uiTimer_ && !settings_.chapterAutoSkip && !floatingDeckMinimized()) uiTimer_->stop();
}

// ---- UI ------------------------------------------------------------------

void PlaylistDock::buildUi() {
    iconButtons_.clear();
    auto* root = new PlaylistAlphaRoot(this);
    root->setObjectName("pldRoot");
    auto* col = new QVBoxLayout(root);
    col->setContentsMargins(4, 4, 4, 4);
    col->setSpacing(3);

    auto inlineLabel = [this](const QString& text) {
        auto* l = new QLabel(text);
        l->setProperty("pldSecondaryThemeLabel", true);
        QPalette pal = l->palette();
        pal.setColor(QPalette::WindowText, pld::style::textSecondary(palette()));
        l->setPalette(pal);
        return l;
    };

    // Icon-only push button. Dropping the caption is what lets a full row of
    // controls fit a narrow dock; the localized description moves to the
    // tooltip, and the equally localized name stays available to screen readers
    // through accessibleName. Buttons are keyboard-reachable: they used to be
    // Qt::NoFocus, which made every one of them unreachable by Tab while the
    // accessible names claimed otherwise.
    auto mk = [this](const QString& icon, const QString& name, const QString& tip) {
        const int px = isPaddedActionIcon(icon) ? kButtonPx : toolbarIconSize(icon);
        auto* b = new QPushButton(tintedIcon(icon, px), QString());
        b->setToolTip(tip);
        b->setAccessibleName(name);
        b->setAccessibleDescription(tip);
        b->setIconSize(QSize(px, px));
        b->setFixedSize(kButtonPx, kButtonPx);
        b->setProperty("pldIcon", true);
        b->setCursor(Qt::ArrowCursor);
        iconButtons_.append({QPointer<QPushButton>(b), icon});
        return b;
    };

    // ---- Playlist library --------------------------------------------------
    // A show is rarely one list: a warm-up set, the main set, a folder of
    // stingers. The picker is one row; everything else about a playlist lives
    // behind its menu, so a narrow dock does not grow a panel for it.
    auto* libRow = new QHBoxLayout();
    // R77: optical gaps, measured from the R76 screenshot at 125% DPI.
    // Label edges need more spacing than icon cells, whose artwork has padding.
    libRow->setContentsMargins(6, 4, 0, 0);
    libRow->setSpacing(0);
    libRow->addWidget(inlineLabel(T("Section.Playlists")), 0, Qt::AlignVCenter);
    libRow->addSpacing(9);
    playlistCombo_ = new QComboBox();
    playlistCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    keepComboNarrow(playlistCombo_);
    playlistCombo_->setObjectName("pldPlaylistPicker");
    playlistCombo_->setFixedHeight(kButtonPx);
    playlistCombo_->setAccessibleName(T("Section.Playlists"));
    auto* libMenuBtn = mk(":/icons/library.svg", T("Btn.PlaylistMenu"), T("Tip.PlaylistMenu"));
    libRow->addWidget(playlistCombo_, 1, Qt::AlignVCenter);
    libRow->addSpacing(5);
    libRow->addWidget(libMenuBtn, 0, Qt::AlignVCenter);
    libRow->addSpacing(2);


    // ---- Media source (one row: inline label + picker + rescan) -----------
    auto* srcRow = libRow;
    srcRow->addWidget(inlineLabel(T("Section.MediaSource")), 0, Qt::AlignVCenter);
    srcRow->addSpacing(9);
    sourceCombo_ = new QComboBox();
    sourceCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    keepComboNarrow(sourceCombo_);
    sourceCombo_->setObjectName("pldSourcePicker");
    sourceCombo_->setFixedHeight(kButtonPx);
    sourceCombo_->setAccessibleName(T("Section.MediaSource"));
    auto* refreshBtn = mk(":/icons/refresh.svg", T("Btn.Refresh"), T("Tip.Refresh"));
    // R79: distribute only the flexible picker width, preserving R77 gaps.
    libRow->setStretchFactor(playlistCombo_, 11);
    srcRow->addWidget(sourceCombo_, 9, Qt::AlignVCenter);
    for (auto* combo : {playlistCombo_, sourceCombo_}) {
        combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        combo->setMinimumWidth(64);
        combo->view()->setTextElideMode(Qt::ElideNone);
    }
    srcRow->addSpacing(5);
    srcRow->addWidget(refreshBtn, 0, Qt::AlignVCenter);
    // Isolate the upper row/list gap from the other vertical gaps.
    auto* upperStack = new QVBoxLayout();
    upperStack->setObjectName(QStringLiteral("pldUpperStack"));
    upperStack->setContentsMargins(0, 0, 0, 0);
    upperStack->setSpacing(3);
    upperStack->addLayout(srcRow);
    col->addLayout(upperStack, 1);

    // ---- Now playing card -------------------------------------------------
    // Everything about the clip on air in one block: title, position, transport.
    // It used to be spread over three widgets in three parts of the dock.
    card_ = new QFrame();
    card_->setObjectName("pldCard");
    auto* cardCol = new QVBoxLayout(card_);
    cardCol->setContentsMargins(4, 2, 4, 1);
    cardCol->setSpacing(0); // measured optical gaps; preserve all control hit areas

    auto* nowBand = new QWidget(card_);
    nowBand->setObjectName(QStringLiteral("pldNowPlayingBand"));
    nowBand->setAttribute(Qt::WA_StyledBackground, true);
    auto* titleRow = new QHBoxLayout(nowBand);
    titleRow->setContentsMargins(2, 0, 2, 0);
    titleRow->setSpacing(0);
    auto* nowTitle = new NowPlayingLabel();
    nowTitle_ = nowTitle;
    QFont titleFont = nowTitle_->font();
    titleFont.setBold(true);
    if (titleFont.pointSizeF() > 0)
        titleFont.setPointSizeF(titleFont.pointSizeF() + 1.0);
    else if (titleFont.pixelSize() > 0)
        titleFont.setPixelSize(titleFont.pixelSize() + 1);
    nowTitle_->setFont(titleFont);
    nowTitle_->setAccessibleName(T("Card.NowPlaying"));
    nowState_ = new NowPlayingStateLabel();
    nowState_->setFont(titleFont);
    nowState_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    nowState_->setTextFormat(Qt::PlainText);
    nowState_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    titleRow->addWidget(nowState_);
    nowMeta_ = new QLabel();
    nowMeta_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    // The title shortens to make room; the duration never does.
    nowMeta_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    titleRow->addWidget(nowTitle_, 1);
    nowMeta_->setParent(card_);
    nowMeta_->hide();
    cardCol->addWidget(nowBand);
    cardCol->addSpacing(2); // keep the seek handle clear of the title band

    seek_ = new SeekSlider();
    seek_->setObjectName("pldSeek");
    seek_->setCursor(Qt::ArrowCursor);
    seek_->setRange(0, 1000);
    seek_->setValue(0);
    seek_->setAccessibleName(T("Card.Progress"));
    seek_->setToolTip(T("Card.Progress"));
    auto* seekSlider = static_cast<SeekSlider*>(seek_);
    seekPreview_ = new SeekPreview(seekSlider, [this]() -> SeekPreview::Target {
        if (obsShutdown_ || !controller_.isBound() ||
            (!controller_.isPlaying() && !controller_.isPaused())) return {};
        const auto* item = playlist_.current();
        if (!item) return {};
        const QString path = QString::fromStdString(controller_.currentFile());
        if (path.isEmpty() || QDir::cleanPath(path).compare(QDir::cleanPath(QString::fromStdString(item->path)), Qt::CaseInsensitive) != 0)
            return {};
        const qint64 duration = controller_.currentDurationMs();
        return duration > 0 ? SeekPreview::Target{path, duration} : SeekPreview::Target{};
    }, [seekSlider](int x) { return seekSlider->previewValueAt(x); });
    seekPreview_->configure(settings_.seekPreviewEnabled, settings_.seekPreviewWidth, settings_.seekPreviewDelayMs);
    seekPreview_->configureChapters(settings_.chapterMarkersEnabled,
        [seekSlider](const QList<QPair<int, bool>>& markers) { seekSlider->setChapterMarkers(markers); });
    seekPreview_->setChapterSkipWords(settings_.chapterSkipWords, settings_.chapterPartialMatch);
    seekPreview_->setChapterKeepRules(settings_.chapterKeepRules);
    seekPreview_->configureAutoSkip(settings_.chapterAutoSkip);
    auto* seekRow = new QHBoxLayout();
    seekRow->setContentsMargins(0, 0, 0, 0);
    seekRow->setSpacing(0);
    seekRow->addWidget(seek_);
    cardCol->addLayout(seekRow);

    timeLabel_ = new ElidedLabel();
    static_cast<ElidedLabel*>(timeLabel_)->setAutoToolTip(true);
    // Tabular figures: a proportional font makes the counter jitter as digits
    // change, which is exactly what peripheral vision notices.
    timeLabel_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    timeLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    timeLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto* upNext = new ElidedLabel();
    upNext->setAutoToolTip(true);
    upNext->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    upNext_ = upNext;

    auto* trRow = new LeftShiftHBoxLayout(6);
    trRow->setContentsMargins(0, 0, 0, 0);
    trRow->setSpacing(1);
    auto* prevBtn = mk(":/icons/skip-back.svg", T("Btn.Prev"), T("Tip.Prev"));
    playPauseBtn_ = mk(":/icons/pause.svg", T("Btn.Pause"), T("Tip.Pause"));
    playPauseBtn_->setObjectName("pldPauseToggle");
    playPauseBtn_->setCheckable(true);
    auto* stopBtn = mk(":/icons/stop.svg", T("Btn.Stop"), T("Tip.Stop"));
    auto* nextBtn = mk(":/icons/skip-forward.svg", T("Btn.Next"), T("Tip.Next"));
    muteBtn_ = mk(":/icons/volume.svg", T("Btn.Mute"), T("Tip.Mute"));
    muteBtn_->setCheckable(true);
    auto* playSelBtn = mk(":/icons/play.svg", T("Btn.Play"), T("Tip.Play"));
    for (auto* b : {prevBtn, playSelBtn, playPauseBtn_, stopBtn, nextBtn, muteBtn_}) {
        b->setFixedSize(kButtonPx, kButtonPx);
        trRow->addWidget(b);
    }
    // Momentary transport actions use the same accent as persistent modes,
    // but only while held. QPushButton also emits these signals for keyboard use.
    for (const auto& entry : iconButtons_) {
        auto* b = entry.first.data();
        if (b != prevBtn && b != playSelBtn && b != stopBtn && b != nextBtn) continue;
        const QString glyph = entry.second;
        b->setProperty("pldMomentary", true);
        connect(b, &QPushButton::pressed, this, [this, b, glyph]() {
            b->setIcon(tintedIcon(glyph, b->iconSize().width(), true));
        });
        connect(b, &QPushButton::released, this, [this, b, glyph]() {
            b->setIcon(tintedIcon(glyph, b->iconSize().width()));
        });
    }
    volume_ = new QSlider(Qt::Horizontal);
    volume_->setObjectName("pldVolume");
    volume_->setRange(0, 100);
    volume_->setFixedWidth(80);
    volume_->setFixedHeight(24);
    volume_->setAccessibleName(T("Btn.Mute") + QStringLiteral(" / Volume"));
    volume_->setEnabled(false);
    trRow->addWidget(volume_);
    connect(volume_, &QSlider::valueChanged, this, [this](int value) {
        if (controller_.isBound()) controller_.setVolume(value / 100.0f);
        volume_->setToolTip(QString::number(value) + QStringLiteral("%"));
    });
    trRow->addWidget(upNext_);
    trRow->addWidget(timeLabel_, 1);
    const auto modeButton = [this, mk, root](pld::EndMode mode, const char* key, const char* tip, const QString& paths) {
        const QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"white\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">") + paths + QStringLiteral("</svg>");
        auto* button = mk(svg, T(key), T(tip));
        button->setFixedSize(kButtonPx, kButtonPx);
        button->setProperty("pldEndMode", static_cast<int>(mode));
        button->setParent(root);
        connect(button, &QPushButton::clicked, this, [this, mode]() {
            wsSetMode(static_cast<int>(engine_.mode() == mode ? pld::EndMode::PlayNext : mode));
        });
        return button;
    };
    auto* loopBtn = modeButton(pld::EndMode::Loop, "OnEnd.Loop", "OnEndTip.Loop", QStringLiteral("<path d=\"M3 10 A9 9 0 0 1 19 6 L22 10 M22 3 V10 H15 M21 14 A9 9 0 0 1 5 18 L2 14 M2 21 V14 H9\"/>"));
    auto* shuffleBtn = modeButton(pld::EndMode::Shuffle, "OnEnd.Shuffle", "OnEndTip.Shuffle", QStringLiteral("<path d=\"M2 6 H5 C10 6 14 18 19 18 H22 M18 14 L22 18 L18 22 M2 18 H5 C10 18 14 6 19 6 H22 M18 2 L22 6 L18 10\"/>"));
    auto* repeatBtn = modeButton(pld::EndMode::RepeatOne, "OnEnd.RepeatOne", "OnEndTip.RepeatOne", QStringLiteral("<path d=\"M4 10 V5 H20 L16 1 M20 5 L16 9 M20 14 V19 H4 L8 15 M4 19 L8 23 M11 10 L13 8 V15\"/>"));
    shuffleBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(shuffleBtn, &QWidget::customContextMenuRequested, this, [this, shuffleBtn](const QPoint& p) {
        showWorkMenu(shuffleBtn->mapToGlobal(p));
    });
    cardCol->addLayout(trRow);

    // ---- Filter -----------------------------------------------------------
    auto* filterPanel = new QWidget(root);
    auto* filterRow = new QHBoxLayout(filterPanel);
    filterRow->setContentsMargins(4, 0, 4, 0);
    filterRow->setSpacing(1);
    filterEdit_ = new QLineEdit();
    filterEdit_->setObjectName("pldSearchEdit");
    filterEdit_->setClearButtonEnabled(true);
    filterEdit_->setPlaceholderText(T("Filter.Placeholder"));
    filterEdit_->setAccessibleName(T("Filter.Placeholder"));
    filterEdit_->setMaxLength(512);
    searchRow_ = -1;
    filterEdit_->addAction(tintedIcon(":/icons/search.svg", toolbarIconSize(QStringLiteral(":/icons/search.svg"))), QLineEdit::LeadingPosition);
    filterCount_ = new QLabel();
    filterCount_->setAccessibleName(T("Filter.Matches.Name"));
    filterEdit_->setFixedHeight(kButtonPx);
    filterRow->addWidget(filterEdit_, 1, Qt::AlignVCenter);
    filterRow->addWidget(filterCount_, 0, Qt::AlignVCenter);
    auto* searchPrev = mk(":/icons/chevron-up.svg", T("Btn.Prev"), T("Btn.Prev"));
    auto* searchNext = mk(":/icons/chevron-down.svg", T("Btn.Next"), T("Btn.Next"));
    searchPrev->setFixedSize(kButtonPx, kButtonPx);
    searchNext->setFixedSize(kButtonPx, kButtonPx);
    filterRow->addWidget(searchPrev, 0, Qt::AlignVCenter);
    filterRow->addWidget(searchNext, 0, Qt::AlignVCenter);
    connect(searchPrev, &QPushButton::clicked, root, [this]() { moveSearch(-1); });
    connect(searchNext, &QPushButton::clicked, root, [this]() { moveSearch(1); });
    auto* searchForward = new QShortcut(QKeySequence(Qt::Key_Return), filterPanel);
    searchForward->setContext(Qt::WidgetWithChildrenShortcut);
    connect(searchForward, &QShortcut::activated, root, [this]() { moveSearch(1); });
    auto* searchBackward = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Return), filterPanel);
    searchBackward->setContext(Qt::WidgetWithChildrenShortcut);
    connect(searchBackward, &QShortcut::activated, root, [this]() { moveSearch(-1); });
    filterPanel->hide();

    // ---- The list, which is what the dock is for --------------------------
    model_ = new PlaylistModel(this);
    list_ = new PlaylistView();
    list_->installEventFilter(this);
    list_->setModel(model_);
    // Preserve the standard delayed item tooltip; scope the PotPlayer colors to this view.
    list_->setStyleSheet(QStringLiteral("QToolTip { background-color:#F8F8F8; color:#404040; border:1px solid #B0B0B0; }"));
    QFont listFont(settings_.playlistFont, settings_.playlistFontSize);
    listFont.setWeight(QFont::Normal);
    list_->setFont(listFont);
    filterEdit_->setFont(listFont);
    filterEdit_->setFixedHeight(qMax(kButtonPx, filterEdit_->fontMetrics().height() + 8));
    list_->setItemDelegate(new ItemDelegate(listFont, list_));
    list_->setPlaceholder(T("Empty.Title"), T("Empty.Hint"));
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setTextElideMode(Qt::ElideRight);
    upperStack->addWidget(list_, 1);
    col->addWidget(filterPanel);
    col->addWidget(card_);

    // ---- Ops toolbar, attached under the thing it edits --------------------
    auto* opsRow = new QHBoxLayout();
    opsRow->setSpacing(1);
    opsRow->setContentsMargins(1, 0, 7, 0);
    auto* addBtn = mk(":/icons/plus.svg", T("Btn.Add"), T("Tip.Add"));
    auto* rmBtn = mk(":/icons/minus.svg", T("Btn.Remove"), T("Tip.Remove"));
    auto* upBtn = mk(":/icons/chevron-up.svg", T("Btn.Up"), T("Tip.Up"));
    auto* downBtn = mk(":/icons/chevron-down.svg", T("Btn.Down"), T("Tip.Down"));
    auto* renameBtn = mk(":/icons/pencil.svg", T("Btn.Rename"), T("Tip.Rename"));
    auto* clrBtn = mk(":/icons/trash.svg", T("Btn.Clear"), T("Tip.Clear"));
    undoBtn_ = mk(":/icons/undo.svg", T("Btn.Undo"), T("Tip.Undo"));
    for (auto* b : {addBtn, rmBtn, upBtn, downBtn, renameBtn, clrBtn, undoBtn_}) {
        b->setParent(root);
        b->hide();
    }
    opsRow->addStretch(1);
    // Shortens before it widens the dock: the buttons beside it are the part
    // that must stay whole.
    auto* totals = new QLabel();
    totals->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    totals->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    totalsLabel_ = totals;
    auto* selectedTotals = new QLabel();
    selectedTotals->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    selectedTotals->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    selectedTotalsLabel_ = selectedTotals;
    opsRow->addWidget(selectedTotalsLabel_);
    opsRow->addSpacing(12);
    opsRow->addWidget(totalsLabel_);
    col->addLayout(opsRow);
    connect(list_->selectionModel(), &QItemSelectionModel::selectionChanged,
            selectedTotals, [this]() { updateSelectedTotals(); });

    // ---- End-of-clip mode and playlist files, one row ---------------------
    endCombo_ = new QComboBox(root);
    endCombo_->hide();
    endCombo_->setAccessibleName(T("OnEnd.Label"));
    // The mapping is the table, not the row order: inserting a mode in the
    // middle of the menu used to silently reassign every mode after it.
    for (const auto& m : pld::kEndModes) {
        endCombo_->addItem(T(m.key), static_cast<int>(m.mode));
        endCombo_->setItemData(endCombo_->count() - 1, T(m.tipKey), Qt::ToolTipRole);
    }
    const int modeIdx = endCombo_->findData(static_cast<int>(engine_.mode()));
    endCombo_->setCurrentIndex(modeIdx >= 0 ? modeIdx : 0);
    endCombo_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    endCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    int endTextWidth = 0;
    for (int i = 0; i < endCombo_->count(); ++i)
        endTextWidth = std::max(endTextWidth, endCombo_->fontMetrics().horizontalAdvance(endCombo_->itemText(i)));
    endCombo_->setMinimumWidth(endTextWidth + 48);
    endCombo_->view()->setMinimumWidth(endTextWidth + 48);
    endCombo_->view()->setTextElideMode(Qt::ElideNone);
    auto* saveBtn = mk(":/icons/save.svg", T("Btn.Save"), T("Tip.Save"));
    auto* openBtn = mk(":/icons/folder-open.svg", T("Btn.Open"), T("Tip.Open"));
    opsRow->insertWidget(0, saveBtn);
    opsRow->insertWidget(1, openBtn);

    auto* loaded = new ElidedLabel(T("NoPlaylist"));
    loaded->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    loadedLabel_ = loaded;

    // One line, always reserved. The status text comes and goes after almost
    // every action; a wrapping label that was empty and then not made the whole
    // dock grow and shrink under the operator's hand each time. Here it only
    // changes what is drawn: a longer message is shortened, with the full text
    // in the tooltip.
    auto* status = new ElidedLabel();
    status->setAutoToolTip(true);
    status_ = status;
    status_->hide();

    // The version is a plain, fixed-width label. It used to be a rich-text label
    // that also carried the "update to vX.Y.Z" link: a QLabel's minimum width is
    // the width of its whole text, so once an update was announced the label
    // refused to be narrower than "v1.4.0 - update to v1.4.1 (arrow)" and spilled
    // out of the dock over its neighbours (and held the OBS window wider than the
    // screen). The link is its own label now, which shortens instead.
    versionLabel_ = new QLabel(QStringLiteral("v%1").arg(PLD_VERSION));
    versionLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    versionLabel_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    versionLabel_->setToolTip(T("Tip.Version"));
    auto* updateLink = new ElidedLabel();
    updateLink->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    updateLink->setAutoToolTip(true);
    updateLink->setCursor(Qt::PointingHandCursor);
    QPalette linkPal = updateLink->palette();
    linkPal.setColor(QPalette::WindowText, palette().color(QPalette::Link));
    updateLink->setPalette(linkPal);
    QFont linkFont = updateLink->font();
    linkFont.setUnderline(true);
    updateLink->setFont(linkFont);
    updateLink->installEventFilter(this);
    updateLink_ = updateLink;
    updateLink_->setVisible(!updateText_.isEmpty());
    updateLink_->setText(updateText_);
    auto* settingsBtn = mk(":/icons/settings.svg", T("Btn.Settings"), T("Tip.Settings"));
    versionLabel_->setParent(root);
    versionLabel_->hide();
    opsRow->insertWidget(2, settingsBtn);
    auto* searchBtn = mk(":/icons/search.svg", T("Filter.Placeholder"), T("Filter.Placeholder"));
    opsRow->insertWidget(3, searchBtn);
    opsRow->insertWidget(4, loopBtn);
    opsRow->insertWidget(5, shuffleBtn);
    opsRow->insertWidget(6, repeatBtn);
    // All toolbar buttons use the common metrics from mk().
    const auto openSearch = [this, filterPanel]() {
        filterPanel->show();
        filterEdit_->setFocus(Qt::ShortcutFocusReason);
        filterEdit_->selectAll();
    };
    const auto closeSearch = [this, filterPanel]() {
        filterEdit_->clear();
        filterPanel->hide();
        if (list_) list_->setFocus();
    };
    const auto toggleSearch = [filterPanel, openSearch, closeSearch]() {
        if (!filterPanel->isHidden()) closeSearch();
        else openSearch();
    };
    connect(searchBtn, &QPushButton::clicked, root, toggleSearch);
    auto* closeSearchShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), filterPanel);
    closeSearchShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(closeSearchShortcut, &QShortcut::activated, root, closeSearch);
    loadedLabel_->setParent(root);
    loadedLabel_->hide();
    opsRow->insertWidget(7, status_, 1);
    opsRow->insertWidget(8, updateLink_);


    // buildUi() runs again on a language change, so swap the previous contents
    // out rather than stacking a second widget in the layout.
    auto* outer = qobject_cast<QVBoxLayout*>(layout());
    if (!outer) {
        outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
    }
    if (content_) {
        outer->removeWidget(content_);
        content_->hide();
        content_->deleteLater();
    }
    outer->addWidget(root);
    content_ = root;
    // Leave the list and its viewport on their existing position-aware path.
    // Only the surrounding content accepts append drops; never the OBS host.
    const auto enableAppendDrop = [this](QWidget* widget) {
        widget->setProperty("pldAppendDrop", true);
        widget->setAcceptDrops(true);
        widget->installEventFilter(this);
    };
    enableAppendDrop(root);
    enableAppendDrop(card_);
    for (auto* child : root->findChildren<QWidget*>()) {
        if (child == card_ || child == list_ || list_->isAncestorOf(child) ||
            child->window() != root->window()) continue;
        // Native drop targets (e.g. the search field) otherwise consume URLs.
        // Non-media drops still use their original event handling.
        if (child->acceptDrops()) enableAppendDrop(child);
    }
    root->setStyleSheet(pld::style::sheet(palette()));
    applyPlaylistBackground();

    connect(settingsBtn, &QPushButton::clicked, this, &PlaylistDock::onOpenSettings);
    connect(libMenuBtn, &QPushButton::clicked, this, &PlaylistDock::onPlaylistMenu);
    connect(refreshBtn, &QPushButton::clicked, this, &PlaylistDock::refreshSources);
    connect(addBtn, &QPushButton::clicked, this, &PlaylistDock::onAddFiles);
    connect(rmBtn, &QPushButton::clicked, this, &PlaylistDock::onRemove);
    connect(upBtn, &QPushButton::clicked, this, &PlaylistDock::onUp);
    connect(downBtn, &QPushButton::clicked, this, &PlaylistDock::onDown);
    connect(renameBtn, &QPushButton::clicked, this, &PlaylistDock::onRename);
    connect(clrBtn, &QPushButton::clicked, this, &PlaylistDock::onClear);
    connect(undoBtn_, &QPushButton::clicked, this, &PlaylistDock::onUndo);
    connect(playSelBtn, &QPushButton::clicked, this, [this]() {
        if (obsShutdown_ || !list_) return;
        const auto rows = selectedRows();
        const QModelIndex focus = list_->currentIndex();
        // A single highlighted row wins even when Qt retains another focus row.
        const int selected = rows.size() == 1 ? rows.front() :
            (focus.isValid() ? focus.row() : -1);
        const auto* current = playlist_.current();
        bool matches = false;
        if (current && controller_.isBound() &&
            (selected < 0 || selected == playlist_.currentIndex())) {
            const QString loaded = QString::fromStdString(controller_.currentFile());
            matches = !loaded.isEmpty() &&
                QDir::cleanPath(loaded).compare(QDir::cleanPath(QString::fromStdString(current->path)),
                                                Qt::CaseInsensitive) == 0;
        }
        using State = pld::TransportMediaState;
        using Action = pld::TransportPlayAction;
        const State state = controller_.isPaused() ? State::Paused :
            controller_.isPlaying() ? State::Playing :
            controller_.showingUnfinishedClip() ? State::Opening : State::Other;
        const auto action = pld::transportPlayAction(selected, playlist_.currentIndex(), matches, state);
        if (action == Action::Start) {
            playIndex(selected);
        } else if (action == Action::Resume) {
            // Resume explicitly, never toggle based on a second state sample.
            sceneResume_.cancelHold();
            recordPlayback(true);
            engine_.resumeAfterStop();
            controller_.play();
            updateTransportIcons();
            QTimer::singleShot(kDurationRetryMs, this, [this]() { updateTransportIcons(); });
        }
    });
    connect(prevBtn, &QPushButton::clicked, this, &PlaylistDock::onPrev);
    connect(playPauseBtn_, &QPushButton::clicked, this, &PlaylistDock::onTogglePlayPause);
    connect(stopBtn, &QPushButton::clicked, this, &PlaylistDock::onStop);
    connect(nextBtn, &QPushButton::clicked, this, &PlaylistDock::onNext);
    connect(muteBtn_, &QPushButton::clicked, this, &PlaylistDock::onToggleMonitoring);
    muteBtn_->installEventFilter(this);
    connect(saveBtn, &QPushButton::clicked, this, &PlaylistDock::onSavePlaylist);
    connect(openBtn, &QPushButton::clicked, this, &PlaylistDock::onOpenPlaylist);

    connect(list_, &QAbstractItemView::doubleClicked, this,
            [this](const QModelIndex&) { onPlaySelected(); });
    connect(list_, &PlaylistView::filesDropped, this, &PlaylistDock::onFilesDropped);
    connect(list_, &PlaylistView::playRequested, this, &PlaylistDock::onPlaySelected);
    connect(list_, &PlaylistView::removeRequested, this, &PlaylistDock::onRemove);
    connect(list_, &PlaylistView::renameRequested, this, &PlaylistDock::onRename);
    connect(list_, &QWidget::customContextMenuRequested, this, &PlaylistDock::onContextMenu);
    connect(model_, &PlaylistModel::renameRequested, this, &PlaylistDock::onItemRenamed);
    connect(model_, &PlaylistModel::moveRequested, this, &PlaylistDock::onRowsMoved);
    connect(filterEdit_, &QLineEdit::textChanged, this, &PlaylistDock::onFilterChanged);
    connect(seek_, &QSlider::sliderReleased, this, &PlaylistDock::onSeekReleased);
    connect(seek_, &QSlider::sliderMoved, this, [this](int position) {
        if (playlist_.currentIndex() < 0) return;
        const long long dur = controller_.currentDurationMs();
        if (dur > 0) timeLabel_->setText(seekTimeText(dur * position / 1000, dur));
    });
    connect(sourceCombo_, &QComboBox::currentIndexChanged, this, &PlaylistDock::onSourceChanged);
    connect(playlistCombo_, &QComboBox::currentIndexChanged, this,
            &PlaylistDock::onPlaylistSelected);
    connect(endCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        engine_.setMode(pld::endModeFromInt(endCombo_->currentData().toInt()));
        if (settings_.workShowOrder || engine_.workShuffleActive()) rebuildList();
        retintIcons();
        saveSettings();
        updateNowPlaying();
        snapshotStatus();
    });

    // Keyboard: the dock is fully operable without a mouse. Scoped to this
    // widget so none of it fights OBS's own shortcuts.
    auto shortcut = [this](QKeySequence::StandardKey key, void (PlaylistDock::*fn)()) {
        auto* s = new QShortcut(QKeySequence(key), this);
        s->setContext(Qt::WidgetWithChildrenShortcut);
        connect(s, &QShortcut::activated, this, fn);
    };
    shortcut(QKeySequence::Undo, &PlaylistDock::onUndo);
    shortcut(QKeySequence::Redo, &PlaylistDock::onRedo);
    auto* findShortcut = new QShortcut(QKeySequence(QKeySequence::Find), root);
    findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, root, toggleSearch);

    retintIcons();
    lastTransportState_ = -1; // the button is new; whatever it showed is gone
    lastMuteState_ = -1;
    updatePlaylistCombo();
    rebuildList();
    updateNowPlaying();
    updateTransportIcons();
    updateMuteButton();
}

QString PlaylistDock::itemText(int row) const {
    return QString::fromStdString(playlist_.items()[row].title);
}

void PlaylistDock::rebuildList() {
    if (!model_ || !list_) return;
    // A model reset drops the selection, so it is put back afterwards: the user
    // chose those rows, and a duration arriving is no reason to lose them.
    const int currentRow = list_->currentIndex().row();
    const std::vector<int> selected = selectedRows();

    QVector<PlaylistRow> rows;
    rows.reserve(playlist_.size());
    QHash<QString, bool> liveCache;
    const bool workView = settings_.workGrouped || settings_.workColorsEnabled ||
                          settings_.workShowOrder || settings_.workMarkPlayed || engine_.workShuffleActive() || engine_.hasQueuedWork();
    const auto* plan = workView ? &engine_.workPlan() : nullptr;
    QHash<int, int> plannedPositions;
    if (plan && settings_.workShowOrder && engine_.workShuffleActive()) {
        const auto ordered = plan->orderedRows();
        for (int n = 0; n < static_cast<int>(ordered.size()); ++n) plannedPositions.insert(ordered[n], n + 1);
    }
    QHash<int, QString> groupLabels;
    QSet<int> hidden;
    if (plan && settings_.workGrouped) {
        for (const auto& group : plan->groups) {
            if (group.first.rfind("work:", 0) != 0 || group.second.empty()) continue;
            const QString key = QString::fromStdString(group.first.substr(5));
            const bool folded = settings_.foldedWorks.contains(key);
            const bool playing = plan->keyAt(playlist_.currentIndex()) == group.first;
            int header = group.second.front(), episodes = 0, playingEpisode = 0;
            for (int row : group.second) {
                if (plan->rows[row].kind == pld::WorkRowKind::Episode) ++episodes;
                if (row == playlist_.currentIndex() && plan->rows[row].kind == pld::WorkRowKind::Episode) playingEpisode = episodes;
            }
            if (folded && playing) header = playlist_.currentIndex();
            QString count = playing && playingEpisode > 0
                ? QStringLiteral("%1/%2").arg(playingEpisode).arg(episodes)
                : T("Work.Episodes").arg(episodes);
            if (playing && playingEpisode == 0) count += QStringLiteral(" PV/CM");
            groupLabels.insert(header, QStringLiteral("%1 %2  [%3]").arg(folded ? QStringLiteral("\u25B8") : QStringLiteral("\u25BE"), key, count));
            if (folded) for (int row : group.second) if (row != header) hidden.insert(row);
        }
    }
    for (int i = 0; i < playlist_.size(); ++i) {
        const auto& pi = playlist_.items()[i];
        PlaylistRow row;
        row.path = QString::fromStdString(pi.path);
        // The existence check comes from the cache the scanner fills. It used to
        // be a synchronous stat() per item on every rebuild — on a network share
        // that is a visible freeze on every single click.
        const auto cached = existsCache_.constFind(row.path);
        row.missing = (cached != existsCache_.constEnd()) && !cached.value();
        if (cached != existsCache_.constEnd()) liveCache.insert(row.path, cached.value());
        row.title = QString::fromStdString(pi.title);
        if (row.missing) row.title += QStringLiteral("  \u26A0 ") + T("FileNotFound");
        row.duration = listDuration(pi.durationMs);
        row.current = (i == playlist_.currentIndex());
        QString display = row.title;
        if (groupLabels.contains(i)) display = groupLabels.value(i) + QStringLiteral("  ") + display;
        if (plannedPositions.contains(i)) display = QStringLiteral("[%1] ").arg(plannedPositions.value(i)) + display;
        if (engine_.isQueuedWork(i) && plan && i == plan->groups.at(plan->keyAt(i)).front())
            display = T("Work.NextLabel") + QStringLiteral(" ") + display;
        if (settings_.workMarkPlayed && engine_.played(pi.path)) display = QStringLiteral("\u2713 ") + display;
        if (settings_.workColorsEnabled && plan && !plan->rows[i].key.empty()) {
            const QString key = QString::fromStdString(plan->rows[i].key);
            QColor color(settings_.workColors.value(key).toString());
            if (!color.isValid()) color = QColor::fromHsl(static_cast<int>(qHash(key, 0) % 360), 160, 120);
            row.workInk = color;
            row.ownColorWhenCurrent = settings_.workCurrentOwnColor;
            if (row.current) display = QStringLiteral("\u25B6 ") + display;
        }
        if (display != row.title) row.displayTitle = display;
        rows.append(row);
    }
    existsCache_.swap(liveCache);
    model_->setRows(std::move(rows));
    const bool searching = filterEdit_ && !filterEdit_->text().trimmed().isEmpty();
    if (settings_.workGrouped || groupedRowsApplied_)
        for (int row = 0; row < playlist_.size(); ++row) list_->setRowHidden(row, !searching && hidden.contains(row));
    groupedRowsApplied_ = settings_.workGrouped;

    if (currentRow >= 0 && currentRow < playlist_.size() && !list_->isRowHidden(currentRow))
        list_->setCurrentIndex(model_->index(currentRow));
    if (auto* selection = list_->selectionModel()) {
        for (int row : selected) {
            if (row < 0 || row >= playlist_.size() || list_->isRowHidden(row)) continue;
            selection->select(model_->index(row), QItemSelectionModel::Select);
        }
    }

    applyFilter();
    updateTotals();
    syncWorkOrder();
    if (undoBtn_) undoBtn_->setEnabled(history_.canUndo());
    saveLibrarySoon();
    snapshotStatus();
}

std::vector<int> PlaylistDock::selectedRows() const {
    std::vector<int> rows;
    if (!list_ || !list_->selectionModel()) return rows;
    for (const QModelIndex& index : list_->selectionModel()->selectedIndexes())
        if (index.isValid()) rows.push_back(index.row());
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    return rows;
}

void PlaylistDock::applyFilter() {
    if (!list_ || !model_ || !filterEdit_) return;
    const QString query = filterEdit_->text().trimmed();
    searchMatches_.clear();
    if (!query.isEmpty()) {
        for (int row = 0; row < model_->rowCount(); ++row)
            if (model_->rowAt(row).title.contains(query, Qt::CaseInsensitive))
                searchMatches_.append(row);
    }
    if (!searchMatches_.contains(searchRow_))
        searchRow_ = searchMatches_.isEmpty() ? -1 : searchMatches_.first();
    const int pos = searchMatches_.indexOf(searchRow_);
    if (filterCount_)
        filterCount_->setText(query.isEmpty() ? QString() :
            T("Filter.Matches").arg(pos + 1).arg(searchMatches_.size()));
    static_cast<ItemDelegate*>(list_->itemDelegate())->setSearch(query, searchRow_);
    list_->viewport()->update();
}

void PlaylistDock::moveSearch(int direction) {
    if (searchMatches_.isEmpty() || !list_ || !model_) return;
    const int count = static_cast<int>(searchMatches_.size());
    int pos = static_cast<int>(searchMatches_.indexOf(searchRow_));
    pos = (pos + direction + count) % count;
    searchRow_ = searchMatches_.at(pos);
    if (filterCount_) filterCount_->setText(T("Filter.Matches").arg(pos + 1).arg(count));
    static_cast<ItemDelegate*>(list_->itemDelegate())->setSearch(filterEdit_->text().trimmed(), searchRow_);
    list_->scrollTo(model_->index(searchRow_), QAbstractItemView::PositionAtCenter);
    list_->viewport()->update();
}

void PlaylistDock::onFilterChanged(const QString&) {
    searchRow_ = -1;
    if (settings_.workGrouped) rebuildList();
    applyFilter();
    if (searchRow_ >= 0)
        list_->scrollTo(model_->index(searchRow_), QAbstractItemView::PositionAtCenter);
}

void PlaylistDock::updateTotals() {
    updateSelectedTotals();
    if (!totalsLabel_) return;
    if (playlist_.empty()) {
        totalsLabel_->clear();
        return;
    }
    QString total = QString::fromStdString(formatDuration(playlist_.totalDurationMs()));
    if (playlist_.unknownDurationCount() > 0) total = QStringLiteral("~") + total;
    totalsLabel_->setText(T("Totals").arg(playlist_.size()).arg(total));
    QPalette pal = totalsLabel_->palette();
    const QColor secondary = floatingTitleBackground(QApplication::palette()).lightness() < 128
        ? pld::style::textSecondary(palette()) : QColor("#444444");
    pal.setColor(QPalette::WindowText, secondary);
    totalsLabel_->setPalette(pal);
    totalsLabel_->setStyleSheet(QStringLiteral("color: rgba(%1,%2,%3,%4);")
        .arg(secondary.red()).arg(secondary.green()).arg(secondary.blue()).arg(secondary.alpha()));
}

void PlaylistDock::updateSelectedTotals() {
    if (!selectedTotalsLabel_) return;
    int count = 0;
    long long duration = 0;
    bool unknown = false;
    for (int row : selectedRows()) {
        if (row < 0 || row >= playlist_.size()) continue;
        const auto ms = playlist_.items()[row].durationMs;
        ++count;
        if (ms < 0) unknown = true;
        else duration += ms;
    }
    if (count < 2) {
        selectedTotalsLabel_->clear();
        return;
    }
    QString total = QString::fromStdString(formatDuration(duration));
    if (unknown) total = QStringLiteral("~") + total;
    selectedTotalsLabel_->setText(T("Totals.Selected").arg(count).arg(total));
    QPalette pal = selectedTotalsLabel_->palette();
    pal.setColor(QPalette::WindowText, pld::style::accent(palette()));
    selectedTotalsLabel_->setPalette(pal);
    selectedTotalsLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(pld::style::accent(palette()).name()));
}

void PlaylistDock::setTransportIconState(bool paused) {
    if (!playPauseBtn_) return;
    const int state = paused ? 1 : 0;
    if (state != lastTransportState_) {
        lastTransportState_ = state;
        playPauseBtn_->setIcon(tintedIcon(QStringLiteral(":/icons/pause.svg"), playPauseBtn_->iconSize().width(), paused));
        playPauseBtn_->setToolTip(paused ? T("Tip.ResumePlayback") : T("Tip.Pause"));
    }
    if (playPauseBtn_->isChecked() != paused) {
        const QSignalBlocker blocker(playPauseBtn_);
        playPauseBtn_->setChecked(paused);
    }
}

void PlaylistDock::updateTransportIcons() {
    if (!playPauseBtn_) return;
    setTransportIconState(controller_.isBound() && controller_.isPaused());
}

void PlaylistDock::updateVolume() {
    if (!volume_) return;
    const bool bound = controller_.isBound();
    if (volume_->isEnabled() != bound) volume_->setEnabled(bound);
    if (volume_->isSliderDown()) return;
    const float gain = bound ? controller_.volume() : 0.0f;
    const int value = qRound(qBound(0.0f, gain, 1.0f) * 100.0f);
    if (volume_->value() != value) {
        const QSignalBlocker blocker(volume_);
        volume_->setValue(value);
    }
    const QString tip = QString::number(qRound(gain * 100.0f)) + QStringLiteral("%");
    if (volume_->toolTip() != tip) volume_->setToolTip(tip);
}

void PlaylistDock::updateMuteButton() {
    if (!muteBtn_) return;
    const bool bound = controller_.isBound();
    const bool localMuted = bound && !controller_.monitoringEnabled();
    const bool programMuted = bound && controller_.isMuted();
    const int state = (localMuted ? 1 : 0) | (programMuted ? 2 : 0);
    if (muteBtn_->isEnabled() != bound) muteBtn_->setEnabled(bound);
    updateVolume();
    if (muteBtn_->isChecked() != localMuted) {
        const QSignalBlocker blocker(muteBtn_);
        muteBtn_->setChecked(localMuted);
    }
    if (lastMuteState_ == state) return;
    lastMuteState_ = state;
    const QColor color = state == 3 ? QColor("#b477ed") :
                         state == 2 ? QColor("#ef4444") : QColor();
    muteBtn_->setIcon(tintedIcon(state ? QStringLiteral(":/icons/volume-x.svg")
                                       : QStringLiteral(":/icons/volume.svg"),
                                muteBtn_->iconSize().width(), state == 1, color));
    muteBtn_->setToolTip(T("Tip.MuteDual").arg(
        T(localMuted ? "Audio.StateMuted" : "Audio.StateOn"),
        T(programMuted ? "Audio.StateMuted" : "Audio.StateOn")));
}

void PlaylistDock::updateNowPlayingTitle() {
    if (!nowTitle_ || !nowState_ || obsShutdown_) return;
    const auto* it = playlist_.current();
    const bool playing = it && controller_.isPlaying();
    const bool paused = it && !playing && controller_.isPaused();
    const QString state = playing ? T("Card.StatePlaying") :
                          paused ? T("Card.StatePaused") : QString();
    const QString prefix = state.isEmpty() ? QString() : state + QStringLiteral(": ");
    if (nowState_->text() != prefix) nowState_->setText(prefix);
    static_cast<NowPlayingStateLabel*>(nowState_)->setPlayingState(playing ? 1 : paused ? 2 : 0);
    // Keep the existing band colors and geometry independent of playback text.
    const QString bandColor = lightPlaybackTheme()
        ? QStringLiteral("#DCE3E8") : QStringLiteral("#363C46");
    const QString bandStyle = (playing || paused)
        ? QStringLiteral("QWidget#pldNowPlayingBand { background-color:%1; border:0; border-radius:2px; }").arg(bandColor)
        : QStringLiteral("QWidget#pldNowPlayingBand { background:transparent; border:0; }");
    if (auto* band = nowTitle_->parentWidget()) {
        if (band->objectName() == QStringLiteral("pldNowPlayingBand") &&
            band->styleSheet() != bandStyle)
            band->setStyleSheet(bandStyle);
    }
    // Keep the title row's geometry stable while stopped; its text and glyph are cleared above/below.
    nowState_->setVisible(true);
    nowTitle_->setVisible(true);
    const QString path = playing || paused ? QString::fromStdString(it->path) : QString();
    static_cast<NowPlayingLabel*>(nowTitle_)->setDisplay(QFileInfo(path).fileName(), path, playing);
}

void PlaylistDock::updateNowPlaying() {
    if (!nowTitle_) return;

    // A scheduled start outranks everything else in that line: it is the only
    // thing on screen that says the deck is about to act on its own.
    const long long startMs = library_.active().scheduledStartMs;
    const auto schedule =
        pld::scheduleStatus(startMs, QDateTime::currentMSecsSinceEpoch(), kScheduleWarnSeconds);

    updateNowPlayingTitle();
    const auto* it = playlist_.current();
    if (!it) {
        nowMeta_->clear();
        if (seek_ && !seek_->isSliderDown()) seek_->setValue(0);
        if (timeLabel_) timeLabel_->clear();
    } else {
        nowMeta_->setText(QString::fromStdString(formatDuration(it->durationMs)));
    }

    // What happens next, spelled out: in a live show the operator has to know
    // what the deck will do on its own.
    const bool waiting = engine_.stageIsWaiting();
    bool alarming = waiting;
    if (schedule.state == pld::ScheduleState::Warning ||
        schedule.state == pld::ScheduleState::Waiting) {
        upNext_->setText(T("Card.StartingIn")
                             .arg(QString::fromStdString(formatDuration(schedule.remainingMs))));
        alarming = (schedule.state == pld::ScheduleState::Warning);
    } else if (waiting) {
        upNext_->setText(T("Card.Pending"));
    } else {
        upNext_->clear();
    }
    upNext_->setVisible(!upNext_->text().isEmpty());
    QPalette pal = upNext_->palette();
    pal.setColor(QPalette::WindowText,
                 alarming ? pld::style::warning(palette()) : pld::style::textSecondary(palette()));
    upNext_->setPalette(pal);
}

// ---- Playback ------------------------------------------------------------

void PlaylistDock::playIndex(int row) {
    recordPlayback();
    stagePauseWanted_ = false;
    applyPlayback(engine_.play(row));
}

// One place where an engine decision becomes something the operator can see.
// The engine says what happened; the status line, the duration capture, the
// remote event and the redraw all follow from that, rather than being repeated
// at every call site the way they were when the dock did the deciding itself.
void PlaylistDock::applyPlayback(const pld::PlaybackResult& result) {
    if (result.outcome != pld::PlaybackOutcome::Nothing) sceneResume_.reset();
    if (seekPreview_) {
        seekPreview_->cancel();
        if (result.outcome != pld::PlaybackOutcome::Nothing) seekPreview_->clearChapters();
    }
    if (seek_) static_cast<SeekSlider*>(seek_)->clearPending();
    const int row = result.index;

    switch (result.outcome) {
    case pld::PlaybackOutcome::Started:
        captureRow_ = row;
        capturePath_ = row >= 0 ? QString::fromStdString(playlist_.items()[row].path) : QString();
        captureRetries_ = 0;
        emitVendorItemStarted();
        break;
    case pld::PlaybackOutcome::Staged:
        // The pause is repeated when the source reports it started, because a
        // large or remote file may not have opened yet. Waiting for the signal
        // replaces a pair of guessed timers that let heavy clips slip on air.
        stagePauseWanted_ = true;
        captureRow_ = row;
        capturePath_ = row >= 0 ? QString::fromStdString(playlist_.items()[row].path) : QString();
        captureRetries_ = 0;
        break;
    case pld::PlaybackOutcome::StagePending:
        break;
    case pld::PlaybackOutcome::Stopped: {
        // Only the engine stops on its own, and only at the end of the list.
        obs_data_t* d = obs_data_create();
        pld::emitVendorEvent("playlist-completed", d);
        obs_data_release(d);
        break;
    }
    case pld::PlaybackOutcome::NoSource:
        setStatus(T("Status.NoSourceConfigured"), StatusKind::Error);
        break;
    case pld::PlaybackOutcome::Failed:
        setStatus(T("Status.FailedSetSource"), StatusKind::Error);
        break;
    case pld::PlaybackOutcome::Nothing:
        break;
    }

    // Centre a newly started/staged item once, not on periodic playback ticks.
    // Preserve the user's scroll position during an active list interaction.
    const bool interacting = list_ && (
        (QApplication::mouseButtons() != Qt::NoButton &&
         (list_->underMouse() || list_->verticalScrollBar()->isSliderDown())) ||
        QApplication::activePopupWidget() ||
        (filterEdit_ && filterEdit_->hasFocus()));
    const int previousScroll = list_ ? list_->verticalScrollBar()->value() : 0;
    rebuildList();
    if (list_ && interacting) {
        list_->verticalScrollBar()->setValue(previousScroll);
    } else if (row >= 0 && row < playlist_.size() && list_ && model_) {
        const bool moved = result.outcome == pld::PlaybackOutcome::Started ||
                           result.outcome == pld::PlaybackOutcome::Staged;
        list_->scrollTo(model_->index(row), moved ? QAbstractItemView::PositionAtCenter
                                                 : QAbstractItemView::EnsureVisible);
    }
    updateNowPlaying();
    updateTransportIcons();
}

void PlaylistDock::captureDuration() {
    if (obsShutdown_) return;
    if (captureRow_ < 0 || captureRow_ >= playlist_.size()) return;
    // The item must still be the one this capture was scheduled for. A fixed
    // 700 ms timer had no way to know that, so pressing Next quickly wrote the
    // new clip's duration onto the previous item.
    if (playlist_.currentIndex() != captureRow_) return;
    if (QString::fromStdString(playlist_.items()[captureRow_].path) != capturePath_) return;
    if (playlist_.items()[captureRow_].durationMs >= 0) return;

    const long long d = controller_.currentDurationMs();
    if (d <= 0) {
        // Streaming or slow-opening files report nothing yet; try a few times,
        // then leave it to the background probe.
        if (++captureRetries_ <= kDurationRetries)
            QTimer::singleShot(kDurationRetryMs, this, [this]() { captureDuration(); });
        return;
    }
    auto items = playlist_.items();
    items[captureRow_].durationMs = d;
    playlist_.setItemsKeepCurrent(std::move(items));
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("durations-updated");
}

void PlaylistDock::onMediaStarted() {
    if (obsShutdown_ || !controller_.isBound()) return;
    controller_.reconcilePausedSeekMode();
    // Tells the engine the clip it handed over is really playing, which is what
    // lets it tell a real end from the outgoing clip's (see mediaEnded()).
    engine_.mediaStarted();
    if (stagePauseWanted_) {
        controller_.pause();
        stagePauseWanted_ = false;
    }
    // Opt-in, and off by default: a deck that silently un-mutes itself would put
    // audio on air that the operator had deliberately taken off it. With the
    // setting on, every clip starts audible; with it off, the mute stays exactly
    // where it was put, across clips and across restarts (OBS owns it).
    if (settings_.unmuteOnStart && controller_.isMuted()) controller_.setMuted(false);
    observeSceneResume();
    captureDuration();
    updateTransportIcons();
    recordPlayback(true);
}

void PlaylistDock::onMediaEnded() {
    if (obsShutdown_ || !controller_.isBound()) return;
    const auto result = engine_.mediaEnded();
    if (result.outcome == pld::PlaybackOutcome::Nothing) return;
    if (result.outcome != pld::PlaybackOutcome::Nothing) {
        if (store_.savePlaybackRecord(QJsonObject{})) { recordedPath_.clear(); recordedPosition_ = -1; }
    }
    applyPlayback(result);
    snapshotStatus();
    // The engine answers "nothing to do" for an end that is not one - the
    // outgoing clip's, or one with nothing current - and only a real end may
    // move the program scene.
    if (result.outcome != pld::PlaybackOutcome::Nothing) runAutoSwitch();
}

// Opt-in: when an item that was on air finishes, go to the scene the operator
// chose, with the effect they chose (see SceneSwitch.hpp for when it applies).
void PlaylistDock::runAutoSwitch() {
    if (!settings_.autoSwitchEnabled || settings_.autoSwitchScene.isEmpty()) return;

    obs_source_t* target =
        obs_get_source_by_name(settings_.autoSwitchScene.toUtf8().constData());
    if (!target || !obs_scene_from_source(target)) {
        if (target) obs_source_release(target);
        setStatus(T("Status.AutoSwitchSceneMissing").arg(settings_.autoSwitchScene),
                  StatusKind::Error);
        return;
    }

    pld::AutoSwitchContext context;
    context.enabled = settings_.autoSwitchEnabled;
    context.sceneChosen = true;
    context.sourceInProgram = controller_.isInProgram();
    obs_source_t* program = obs_frontend_get_current_scene();
    context.alreadyThere = (program == target);
    if (program) obs_source_release(program);
    if (!pld::shouldAutoSwitch(context)) {
        obs_source_release(target);
        return;
    }

    // The effect is a transition kind. The one OBS has selected is put back once
    // this switch is over, so the operator's own choice is not left changed.
    const pld::SwitchEffect effect = settings_.autoSwitchEffect;
    obs_source_t* wanted = nullptr;
    struct obs_frontend_source_list transitions = {};
    obs_frontend_get_transitions(&transitions);
    for (size_t i = 0; i < transitions.sources.num; ++i) {
        obs_source_t* candidate = transitions.sources.array[i];
        const char* id = obs_source_get_id(candidate);
        if (id && std::strcmp(id, pld::transitionIdFor(effect)) == 0) {
            wanted = obs_source_get_ref(candidate);
            break;
        }
    }
    obs_frontend_source_list_free(&transitions);

    const bool haveTransition = (wanted != nullptr);
    if (wanted) {
        obs_source_t* current = obs_frontend_get_current_transition();
        if (current != wanted) {
            if (transitionToRestore_.isEmpty() && current)
                transitionToRestore_ = QString::fromUtf8(obs_source_get_name(current));
            obs_frontend_set_current_transition(wanted);
        }
        if (current) obs_source_release(current);
        obs_source_release(wanted);
    } else {
        setStatus(T("Status.AutoSwitchNoTransition").arg(T(pld::switchEffectKey(effect))),
                  StatusKind::Warning);
    }

    // In studio mode the program scene only changes through a transition from
    // preview; outside it, setting the scene is the transition.
    if (obs_frontend_preview_program_mode_active()) {
        obs_frontend_set_current_preview_scene(target);
        obs_frontend_preview_program_trigger_transition();
    } else {
        obs_frontend_set_current_scene(target);
    }
    obs_source_release(target);

    if (haveTransition)
        setStatus(T("Status.AutoSwitched")
                      .arg(settings_.autoSwitchScene, T(pld::switchEffectKey(effect))),
                  StatusKind::Info);
    if (!transitionToRestore_.isEmpty())
        QTimer::singleShot(kTransitionRestoreMs, this, [this]() { restoreTransition(); });
}

void PlaylistDock::transitionStopped() {
    if (transitionToRestore_.isEmpty()) return;
    // Out of the frontend callback, and after OBS has finished with the
    // transition that just ended.
    QTimer::singleShot(0, this, [this]() { restoreTransition(); });
}

void PlaylistDock::restoreTransition() {
    if (transitionToRestore_.isEmpty()) return;
    const QString name = transitionToRestore_;
    transitionToRestore_.clear();
    struct obs_frontend_source_list transitions = {};
    obs_frontend_get_transitions(&transitions);
    for (size_t i = 0; i < transitions.sources.num; ++i) {
        obs_source_t* candidate = transitions.sources.array[i];
        const char* candidateName = obs_source_get_name(candidate);
        if (candidateName && name == QString::fromUtf8(candidateName)) {
            obs_frontend_set_current_transition(candidate);
            break;
        }
    }
    obs_frontend_source_list_free(&transitions);
}

void PlaylistDock::observeSceneResume() {
    if (!settings_.sceneResume || obsShutdown_ || stagePauseWanted_ ||
        !controller_.supportsSceneResume() || playlist_.currentIndex() < 0) {
        sceneResume_.reset();
        return;
    }
    const auto* item = playlist_.current();
    if (!item) { sceneResume_.reset(); return; }
    const QString file = QDir::cleanPath(QString::fromStdString(controller_.currentFile()));
    const QString wanted = QDir::cleanPath(QString::fromStdString(item->path));
    if (file.isEmpty() || file == QStringLiteral(".") || file.compare(wanted, Qt::CaseInsensitive) != 0) {
        sceneResume_.reset();
        return;
    }
    const auto action = sceneResume_.observe(true, controller_.bindingGeneration(),
        file.toCaseFolded().toStdString(), controller_.isInProgram(),
        controller_.isPlaying(), controller_.isPaused());
    if (action == pld::SceneResumeAction::Pause) {
        recordPlayback(true);
        controller_.pause();
        setTransportIconState(true);
    } else if (action == pld::SceneResumeAction::Resume) {
        controller_.play();
        setTransportIconState(false);
    } else return;
    snapshotStatus();
}

void PlaylistDock::programLayoutChanged() {
    if (obsShutdown_) return;
    // Program or preview moved: a clip held behind "Load next (paused)" loads
    // as soon as the bound source is no longer on air.
    const auto result = engine_.programLayoutChanged();
    if (result.outcome == pld::PlaybackOutcome::Nothing) {
        observeSceneResume();
        updateNowPlaying(); // the "staged, waiting" note may have changed
        return;
    }
    applyPlayback(result);
    snapshotStatus();
}

void PlaylistDock::onSourceDeactivated() {
    // Kept as a fallback: a source removed from every scene raises this and no
    // scene change. The primary trigger is programLayoutChanged().
    programLayoutChanged();
}

// ---- Playlist edits ------------------------------------------------------

void PlaylistDock::recordUndo(const QString& label) {
    history_.push(playlist_.items(), playlist_.currentIndex(), label.toStdString());
    if (undoBtn_) undoBtn_->setEnabled(true);
}

void PlaylistDock::applyHistoryState(std::vector<pld::PlaylistItem> items, int /*historicalCurrent*/,
                                     const char* reason) {
    const bool hadCurrent = playlist_.current() != nullptr;
    playlist_.restoreEditedItems(std::move(items));
    if (hadCurrent && !playlist_.current()) {
        sceneResume_.reset();
        stagePauseWanted_ = false;
        engine_.stop();
    }
    engine_.playlistChanged();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged(reason);
}

void PlaylistDock::onUndo() {
    auto items = playlist_.items();
    int current = playlist_.currentIndex();
    std::string label;
    if (!history_.undo(items, current, label)) {
        setStatus(T("Status.NothingToUndo"), StatusKind::Info);
        return;
    }
    applyHistoryState(std::move(items), current, "undo");
    setStatus(T("Status.Undone").arg(QString::fromStdString(label)), StatusKind::Info);
}

void PlaylistDock::onRedo() {
    auto items = playlist_.items();
    int current = playlist_.currentIndex();
    std::string label;
    if (!history_.redo(items, current, label)) return;
    applyHistoryState(std::move(items), current, "redo");
    setStatus(T("Status.Redone").arg(QString::fromStdString(label)), StatusKind::Info);
}

void PlaylistDock::addPaths(const QStringList& paths, bool undoable, int destination) {
    QStringList added;
    int duplicates = 0;
    std::set<std::string> known;
    for (const auto& it : playlist_.items()) known.insert(mediapath::duplicatePathKey(it.path));
    for (const auto& f : paths) {
        const std::string p = f.toStdString();
        if (!mediapath::isMediaFile(p)) continue;
        // The same file twice in one playlist helps nobody, and a watched folder
        // would otherwise add its contents again on every change.
        if (settings_.preventDuplicateAdds && known.count(mediapath::duplicatePathKey(p))) { ++duplicates; continue; }
        known.insert(mediapath::duplicatePathKey(p));
        added << f;
    }
    if (duplicates > 0 && list_)
        list_->showToast(duplicates == 1 ? T("Toast.Duplicate") : T("Toast.Duplicates").arg(duplicates));
    if (added.isEmpty()) return;
    if (undoable) recordUndo(T("Edit.Add"));
    const bool insertAtDrop = destination >= 0;
    const int first = insertAtDrop ? qBound(0, destination, playlist_.size()) : playlist_.size();
    int at = first;
    for (const auto& f : added) {
        const PlaylistItem item{f.toStdString(), mediapath::fileStem(f.toStdString()), -1};
        if (insertAtDrop) playlist_.insert(at++, item);
        else playlist_.add(item);
    }
    engine_.playlistChanged();
    rebuildList();
    if (insertAtDrop) {
        if (auto* selection = list_->selectionModel()) {
            selection->clearSelection();
            selection->setCurrentIndex(model_->index(first, 0), QItemSelectionModel::NoUpdate);
            for (int i = first; i < at; ++i)
                if (!list_->isRowHidden(i))
                    selection->select(model_->index(i, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
        updateNowPlaying();
    }
    emitPlaylistChanged("added");
    setStatus(T("Status.Added").arg(added.size()), StatusKind::Success);
    startScan(added);
}

void PlaylistDock::startScan(const QStringList& paths, bool replacesPlaylist, bool forceProbe) {
    if (obsShutdown_ || !scanner_) return;
    if (paths.isEmpty()) {
        if (replacesPlaylist) scanner_->cancelPending();
        return;
    }
    scanner_->submit(paths, forceProbe || settings_.enableProbe, replacesPlaylist);
}

void PlaylistDock::rescanAll(bool forceProbe) {
    QStringList all;
    all.reserve(playlist_.size());
    for (const auto& it : playlist_.items()) all << QString::fromStdString(it.path);
    existsCache_.clear();
    startScan(all, /*replacesPlaylist=*/true, forceProbe);
}

void PlaylistDock::onScanResults(const QList<ScanResult>& results) {
    if (obsShutdown_) return;
    auto items = playlist_.items();
    bool changed = false;
    QHash<QString, ScanResult> byPath;
    for (const auto& r : results) byPath.insert(r.path, r);
    for (auto& it : items) {
        const QString path = QString::fromStdString(it.path);
        const auto r = byPath.constFind(path);
        if (r == byPath.constEnd()) continue;
        existsCache_.insert(path, r.value().exists);
        if (r.value().durationMs >= 0 && it.durationMs < 0) {
            it.durationMs = r.value().durationMs;
            changed = true;
        }
    }
    if (changed) playlist_.setItemsKeepCurrent(std::move(items));

    // One row at a time rather than a full reset: a batch arriving while the
    // operator is choosing clips must not throw away their selection, their
    // scroll position or an open rename. This is what the model is for.
    if (model_ && model_->rowCount() == playlist_.size()) {
        for (int i = 0; i < playlist_.size(); ++i) {
            const auto& pi = playlist_.items()[i];
            PlaylistRow row = model_->rowAt(i);
            const QString oldTitle = row.title;
            row.path = QString::fromStdString(pi.path);
            const auto cached = existsCache_.constFind(row.path);
            row.missing = (cached != existsCache_.constEnd()) && !cached.value();
            row.title = QString::fromStdString(pi.title);
            if (row.missing) row.title += QStringLiteral("  \u26A0 ") + T("FileNotFound");
            row.duration = listDuration(pi.durationMs);
            row.current = (i == playlist_.currentIndex());
            if (!row.displayTitle.isEmpty() && row.displayTitle.endsWith(oldTitle))
                row.displayTitle.replace(row.displayTitle.size() - oldTitle.size(), oldTitle.size(), row.title);
            const PlaylistRow& shown = model_->rowAt(i);
            if (row.title != shown.title || row.duration != shown.duration ||
                row.missing != shown.missing)
                model_->updateRow(i, row);
        }
        applyFilter();
        updateTotals();
        saveLibrarySoon();
        snapshotStatus();
    } else {
        rebuildList();
    }
    updateNowPlaying();
    if (changed) emitPlaylistChanged("durations-updated");
}

void PlaylistDock::onRecheckFiles() {
    setStatus(T("Status.Rechecking"), StatusKind::Info);
    rescanAll();
}

// NF-10. Files get reorganised between shows, and repairing a playlist full of
// red rows by hand is miserable. The deck knows each file's name and where its
// other files live, which is usually enough to find it again.
void PlaylistDock::onFindMoved() {
    QStringList missing;
    for (const auto& it : playlist_.items()) {
        const QString path = QString::fromStdString(it.path);
        const auto cached = existsCache_.constFind(path);
        if (cached != existsCache_.constEnd() && !cached.value()) missing << path;
    }
    if (missing.isEmpty()) {
        setStatus(T("Status.AllFilesPresent"), StatusKind::Info);
        return;
    }

    // Where to look: the folders the surviving files live in, the watched
    // folder, the folder the playlist file came from, and the last one used.
    QStringList folders;
    for (const auto& it : playlist_.items()) {
        const QString path = QString::fromStdString(it.path);
        const auto cached = existsCache_.constFind(path);
        if (cached != existsCache_.constEnd() && cached.value())
            folders << QFileInfo(path).absolutePath();
    }
    const QString watched = QString::fromStdString(library_.active().watchFolder);
    if (!watched.isEmpty()) folders << watched;
    const QString source = QString::fromStdString(library_.active().sourcePath);
    if (!source.isEmpty()) folders << QFileInfo(source).absolutePath();
    if (!settings_.lastDir.isEmpty()) folders << settings_.lastDir;
    folders.removeDuplicates();

    std::vector<std::string> candidates;
    for (const QString& folder : folders)
        for (const QString& file : mediaFilesIn(folder, /*recursive=*/true))
            candidates.push_back(file.toStdString());

    auto items = playlist_.items();
    int healed = 0;
    int ambiguous = 0;
    for (auto& it : items) {
        if (!missing.contains(QString::fromStdString(it.path))) continue;
        const auto match = pld::findMoved(it.path, candidates);
        if (match.ambiguous) {
            ++ambiguous;
            continue;
        }
        if (match.path.empty()) continue;
        it.path = match.path;
        ++healed;
    }
    if (healed == 0) {
        setStatus(ambiguous > 0 ? T("Status.HealAmbiguous").arg(ambiguous)
                                : T("Status.NoMatchFound"),
                  StatusKind::Warning);
        return;
    }
    recordUndo(T("Edit.Heal"));
    playlist_.setItemsKeepCurrent(std::move(items));
    engine_.playlistChanged();
    rescanAll();
    rebuildList();
    emitPlaylistChanged("healed");
    setStatus(T("Status.Healed").arg(healed), StatusKind::Success);
}

void PlaylistDock::onAddFiles() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this, T("Dlg.AddFiles"), settings_.lastDir,
        T("Dlg.MediaFilter") +
            QStringLiteral(" (*.mp4 *.mov *.mkv *.avi *.webm *.m4v *.mpg *.mpeg *.ts *.flv *.wmv "
                           "*.mp3 *.m4a *.aac *.wav *.flac *.ogg *.opus *.3gp);;All files (*)"));
    if (files.isEmpty()) return;
    settings_.lastDir = QFileInfo(files.first()).absolutePath();
    saveSettings();
    addPaths(files);
}

void PlaylistDock::onAddFolder() {
    const QString dir =
        QFileDialog::getExistingDirectory(this, T("Dlg.AddFolder"), settings_.lastDir);
    if (dir.isEmpty()) return;
    settings_.lastDir = dir;
    saveSettings();
    addPaths(mediaFilesIn(dir, /*recursive=*/true));
}

void PlaylistDock::onFilesDropped(const QStringList& paths, int destination) {
    // Explorer may supply a multi-file drop in selection/lexical order.
    // Sort only the incoming batch, using the same natural filename order
    // as the existing Sort Items menu; preserve the drop boundary.
    QStringList ordered = paths;
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(ordered.begin(), ordered.end(), [&collator](const QString& a, const QString& b) {
        return collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
    });
    // Expand directories only on drop, not during drag enter/move. Keep each
    // folder's naturally sorted contents together, including nested folders.
    QStringList expanded;
    for (const QString& path : ordered) {
        if (QFileInfo(path).isDir())
            expanded.append(mediaFilesIn(path, /*recursive=*/true));
        else
            expanded.append(path);
    }
    addPaths(expanded, true, destination);
}

void PlaylistDock::onRowsMoved(const QVector<int>& rows, int destination) {
    if (rows.isEmpty()) return;
    std::vector<PlaylistItem> moved;
    std::vector<PlaylistItem> rest;
    const int current = playlist_.currentIndex();
    int movedCurrent = -1, restCurrent = -1;

    // Rebuild the order explicitly: the dragged rows come out, and go back in at
    // the destination, counted among the rows that stayed put.
    int insertAt = destination;
    for (int i = 0; i < playlist_.size(); ++i) {
        const bool dragged = rows.contains(i);
        if (dragged && i < destination) --insertAt;
        if (i == current) {
            if (dragged) movedCurrent = static_cast<int>(moved.size());
            else restCurrent = static_cast<int>(rest.size());
        }
        (dragged ? moved : rest).push_back(playlist_.items()[i]);
    }
    if (moved.empty()) return;
    if (insertAt < 0) insertAt = 0;
    if (insertAt > static_cast<int>(rest.size())) insertAt = static_cast<int>(rest.size());

    recordUndo(T("Edit.Reorder"));
    std::vector<PlaylistItem> reordered;
    reordered.reserve(playlist_.items().size());
    reordered.insert(reordered.end(), rest.begin(), rest.begin() + insertAt);
    reordered.insert(reordered.end(), moved.begin(), moved.end());
    reordered.insert(reordered.end(), rest.begin() + insertAt, rest.end());

    playlist_.setItems(std::move(reordered));
    // Preserve the actual row, even when two entries have the same path.
    if (movedCurrent >= 0) playlist_.setCurrent(insertAt + movedCurrent);
    else if (restCurrent >= 0) playlist_.setCurrent(restCurrent + (restCurrent >= insertAt ? static_cast<int>(moved.size()) : 0));
    engine_.playlistChanged();
    rebuildList();
    // Modified 2026-12-05: preserve the dragged items, not their old row numbers.
    if (auto* selection = list_->selectionModel()) {
        const QModelIndex first = model_->index(insertAt);
        const QModelIndex last = model_->index(insertAt + static_cast<int>(moved.size()) - 1);
        if (first.isValid() && last.isValid()) {
            selection->select(QItemSelection(first, last),
                              QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            selection->setCurrentIndex(first, QItemSelectionModel::NoUpdate);
        }
    }
    updateNowPlaying();
    emitPlaylistChanged("moved");
}

void PlaylistDock::onRemove() {
    std::vector<int> rows = selectedRows();
    if (rows.empty()) {
        const int row = list_ ? list_->currentIndex().row() : -1;
        if (row < 0) return;
        rows.push_back(row);
    }
    removeRows(std::move(rows));
}

void PlaylistDock::removeRows(std::vector<int> rows) {
    if (rows.empty()) return;
    const bool hitCurrent =
        std::find(rows.begin(), rows.end(), playlist_.currentIndex()) != rows.end();
    recordUndo(T("Edit.Remove"));
    const int removed = playlist_.removeMany(rows);
    if (removed <= 0) return;
    if (hitCurrent) {
        // The item that was playing is gone, so nothing is current any more —
        // and leaving the source playing a clip the playlist no longer knows
        // about is exactly the confusion this avoids.
        sceneResume_.reset();
        stagePauseWanted_ = false;
        engine_.stop();
        setStatus(T("Status.StoppedItemRemoved"), StatusKind::Warning);
    } else {
        setStatus(T("Status.Removed").arg(removed), StatusKind::Info);
    }
    engine_.playlistChanged();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("removed");
}

void PlaylistDock::onUp() {
    const int r = list_ ? list_->currentIndex().row() : -1;
    if (r <= 0 || r >= playlist_.size()) return;
    // The state to come back to is the one before the move: it has to be
    // recorded first. Recording after it stored the already-moved list, so Undo
    // appeared to do nothing.
    recordUndo(T("Edit.Move"));
    if (!playlist_.moveUp(r)) return;
    // The shuffle bag and a staged clip hold positions; they were left pointing
    // at the old order, so "then:" named one item and the deck loaded another.
    engine_.playlistChanged();
    rebuildList();
    list_->setCurrentIndex(model_->index(r - 1));
    updateNowPlaying();
    emitPlaylistChanged("moved");
}

void PlaylistDock::onDown() {
    const int r = list_ ? list_->currentIndex().row() : -1;
    if (r < 0 || r >= playlist_.size() - 1) return;
    recordUndo(T("Edit.Move")); // before the move, see onUp()
    if (!playlist_.moveDown(r)) return;
    engine_.playlistChanged();
    rebuildList();
    list_->setCurrentIndex(model_->index(r + 1));
    updateNowPlaying();
    emitPlaylistChanged("moved");
}

void PlaylistDock::onClear() {
    if (playlist_.empty()) return;
    // No confirmation dialog: an undo that actually works is better than a
    // prompt people learn to dismiss.
    recordUndo(T("Edit.Clear"));
    recordPlayback();
    if (scanner_) scanner_->cancelPending();
    playlist_.clear();
    engine_.playlistChanged();
    existsCache_.clear();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("cleared");
    setStatus(T("Status.Cleared"), StatusKind::Info);
}

void PlaylistDock::onRename() {
    if (!list_ || !model_) return;
    const QModelIndex index = list_->currentIndex();
    if (!index.isValid()) return;
    list_->edit(index);
}

void PlaylistDock::onItemRenamed(int index, const QString& title) {
    if (index < 0 || index >= playlist_.size() || title.isEmpty()) return;
    recordUndo(T("Edit.Rename"));
    if (playlist_.setTitle(index, title.toStdString()))
        setStatus(T("Status.Renamed").arg(title), StatusKind::Info);
    engine_.invalidateWorkLayout();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("renamed");
}

void PlaylistDock::copyPlaylistItems(int idx) {
    if (!list_ || !model_ || obsShutdown_) return;
    const auto clipboardType = QStringLiteral("application/x-playlist-deck-items+json");
    auto rows = selectedRows();
    if (idx >= 0 && !std::binary_search(rows.begin(), rows.end(), idx)) rows = {idx};
    if (rows.empty() || rows.size() > 10000) return;
    QJsonArray entries;
    QStringList paths;
    for (int row : rows) {
        if (row < 0 || row >= playlist_.size()) continue;
        const auto& item = playlist_.items()[row];
        const auto path = QString::fromStdString(item.path);
        const auto title = QString::fromStdString(item.title);
        if (path.size() > 4096 || title.size() > 4096) return;
        QJsonObject entry;
        entry["path"] = path;
        entry["title"] = title;
        entry["durationMs"] = QString::number(item.durationMs);
        entries.append(entry);
        paths << QDir::toNativeSeparators(path);
    }
    const QByteArray payload = QJsonDocument(entries).toJson(QJsonDocument::Compact);
    if (payload.isEmpty() || payload.size() > 4 * 1024 * 1024) return;
    auto* mime = new QMimeData;
    mime->setData(clipboardType, payload);
    mime->setText(paths.join(QLatin1Char('\n')));
    QGuiApplication::clipboard()->setMimeData(mime);
}

void PlaylistDock::pastePlaylistItems(int destination) {
    if (!list_ || !model_ || obsShutdown_) return;
    const auto clipboardType = QStringLiteral("application/x-playlist-deck-items+json");
    const auto* mime = QGuiApplication::clipboard()->mimeData();
    if (!mime || !mime->hasFormat(clipboardType)) return;
    const QByteArray payload = mime->data(clipboardType);
    if (payload.isEmpty() || payload.size() > 4 * 1024 * 1024) return;
    const auto doc = QJsonDocument::fromJson(payload);
    if (!doc.isArray() || doc.array().size() > 10000) return;
    std::vector<PlaylistItem> accepted;
    int duplicates = 0;
    QStringList scan;
    std::set<std::string> known;
    for (const auto& item : playlist_.items()) known.insert(mediapath::duplicatePathKey(item.path));
    for (const auto& value : doc.array()) {
        if (!value.isObject()) continue;
        const auto obj = value.toObject();
        const auto path = obj.value("path").toString();
        const auto title = obj.value("title").toString();
        if (path.isEmpty() || path.size() > 4096 || title.size() > 4096 ||
            path.contains(QChar(0)) || !QFileInfo(path).isAbsolute()) continue;
        const auto p = path.toStdString();
        if (!mediapath::isMediaFile(p)) continue;
        if (settings_.preventDuplicateAdds && known.count(mediapath::duplicatePathKey(p))) { ++duplicates; continue; }
        known.insert(mediapath::duplicatePathKey(p));
        bool ok = false;
        auto duration = obj.value("durationMs").toString().toLongLong(&ok);
        if (!ok || duration < -1 || duration > 31536000000LL) duration = -1;
        accepted.push_back(PlaylistItem{p, title.isEmpty() ? mediapath::fileStem(p) : title.toStdString(), duration});
        scan << path;
    }
    if (duplicates > 0 && list_)
        list_->showToast(duplicates == 1 ? T("Toast.Duplicate") : T("Toast.Duplicates").arg(duplicates));
    if (accepted.empty()) return;
    recordUndo(T("Edit.Add"));
    const int first = destination < 0 ? playlist_.size() : std::clamp(destination, 0, playlist_.size());
    int at = first;
    for (const auto& item : accepted) playlist_.insert(at++, item);
    engine_.playlistChanged();
    rebuildList();
    if (auto* selection = list_->selectionModel()) {
        selection->clearSelection();
        selection->setCurrentIndex(model_->index(first, 0), QItemSelectionModel::NoUpdate);
        for (int row = first; row < at; ++row)
            if (!list_->isRowHidden(row))
                selection->select(model_->index(row, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    updateNowPlaying();
    emitPlaylistChanged("added");
    setStatus(T("Status.Added").arg(accepted.size()), StatusKind::Success);
    startScan(scan);
}

void PlaylistDock::syncWorkOrder() {
    if (!engine_.workShuffleActive()) return;
    QStringList order;
    for (const auto& key : engine_.workPlan().order) order.append(QString::fromStdString(key));
    const QString name = QString::fromStdString(library_.active().name);
    const QJsonArray saved = QJsonArray::fromStringList(order);
    if (saved != settings_.workOrders.value(name).toArray()) {
        settings_.workOrders.insert(name, saved);
        saveSettings();
    }
}

void PlaylistDock::showWorkMenu(const QPoint& pos) {
    QMenu menu(this);
    const int row = list_ ? list_->currentIndex().row() : -1;
    populateWorkMenu(menu, row);
    menu.exec(pos);
}

void PlaylistDock::populateWorkMenu(QMenu& menu, int row) {
    const auto toggle = [this, &menu](const QString& title, bool* field, const std::function<void()>& action = {}) {
        auto* item = menu.addAction(title);
        item->setCheckable(true);
        item->setChecked(*field);
        connect(item, &QAction::toggled, this, [this, field, action](bool checked) {
            *field = checked;
            if (action) action();
            rebuildList();
            updateNowPlaying();
            saveSettings();
            snapshotStatus();
        });
    };
    toggle(T("Work.Shuffle"), &settings_.workShuffle, [this] { engine_.setWorkShuffle(settings_.workShuffle); });
    toggle(T("Work.ShowOrder"), &settings_.workShowOrder);
    auto* reshuffle = menu.addAction(T("Work.Reshuffle"));
    reshuffle->setEnabled(engine_.workShuffleActive());
    connect(reshuffle, &QAction::triggered, this, [this] { engine_.reshuffleWorks(); rebuildList(); updateNowPlaying(); snapshotStatus(); });
    auto* schedule = menu.addAction(T("Work.Schedule"));
    schedule->setEnabled(engine_.workShuffleActive());
    connect(schedule, &QAction::triggered, this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle(T("Work.Schedule"));
        auto* box = new QVBoxLayout(&dialog);
        auto* list = new QPlainTextEdit(&dialog);
        list->setReadOnly(true);
        QStringList lines;
        const auto order = engine_.workPlan().orderedRows();
        for (int n = 0; n < static_cast<int>(order.size()); ++n) {
            const int i = order[n];
            lines << QStringLiteral("%1. %2%3").arg(n + 1).arg(i == playlist_.currentIndex() ? QStringLiteral("\u25B6 ") : QString(), QString::fromStdString(playlist_.items()[i].title));
        }
        list->setPlainText(lines.join(QLatin1Char('\n')));
        box->addWidget(list);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        box->addWidget(buttons);
        dialog.resize(500, 420);
        dialog.exec();
    });
    menu.addSeparator();
    toggle(T("Work.Grouped"), &settings_.workGrouped);
    toggle(T("Work.Colors"), &settings_.workColorsEnabled);
    toggle(T("Work.OwnColor"), &settings_.workCurrentOwnColor);
    toggle(T("Work.MarkPlayed"), &settings_.workMarkPlayed, [this] { engine_.setMarkPlayed(settings_.workMarkPlayed); });
    connect(menu.addAction(T("Work.ClearPlayed")), &QAction::triggered, this, [this] { engine_.clearPlayed(); rebuildList(); });
    const auto& plan = engine_.workPlan();
    const QString key = row >= 0 && row < static_cast<int>(plan.rows.size())
        ? QString::fromStdString(plan.rows[row].key) : QString();
    if (!key.isEmpty()) {
        auto* fold = menu.addAction((settings_.foldedWorks.contains(key) ? T("Work.Expand") : T("Work.Collapse")));
        connect(fold, &QAction::triggered, this, [this, key] {
            settings_.workGrouped = true;
            if (settings_.foldedWorks.contains(key)) settings_.foldedWorks.removeAll(key);
            else settings_.foldedWorks.append(key);
            rebuildList();
            saveSettings();
        });
        connect(menu.addAction(T("Work.Color")), &QAction::triggered, this, [this, key] {
            QColor old(settings_.workColors.value(key).toString());
            if (!old.isValid()) old = QColor::fromHsl(static_cast<int>(qHash(key, 0) % 360), 160, 120);
            const QColor chosen = QColorDialog::getColor(old, this, T("Work.Color"));
            if (!chosen.isValid()) return;
            settings_.workColors.insert(key, chosen.name());
            settings_.workColorsEnabled = true;
            rebuildList();
            saveSettings();
        });
        connect(menu.addAction(T("Work.QueueNext")), &QAction::triggered, this, [this, row] {
            if (engine_.queueNextWork(row)) { rebuildList(); updateNowPlaying(); snapshotStatus(); }
        });
        connect(menu.addAction(T("Work.ChapterRules")), &QAction::triggered, this, [this, row] { applyWorkChapterRules(row); });
    }
    menu.addSeparator();
    connect(menu.addAction(T("Work.Skip")), &QAction::triggered, this, [this] { recordPlayback(); applyPlayback(engine_.nextWork()); });
    auto* stop = menu.addAction(T("Work.StopAfter"));
    stop->setCheckable(true);
    stop->setChecked(engine_.stopAfterWork());
    connect(stop, &QAction::toggled, this, [this](bool value) { engine_.setStopAfterWork(value); });
}

void PlaylistDock::applyWorkChapterRules(int row) {
    if (!seekPreview_ || row < 0 || row >= playlist_.size()) return;
    const auto& plan = engine_.workPlan();
    auto selected = selectedRows();
    if (std::find(selected.begin(), selected.end(), row) == selected.end()) selected = {row};
    std::set<std::string> keys;
    QList<QStringList> groups;
    for (const int i : selected) {
        if (i < 0 || i >= playlist_.size() || plan.rows[i].key.empty()) continue;
        const auto key = plan.keyAt(i);
        if (!keys.insert(key).second) continue;
        QStringList episodes;
        for (int member : plan.groups.at(key))
            if (plan.rows[member].kind == pld::WorkRowKind::Episode)
                episodes.append(QString::fromStdString(playlist_.items()[member].path));
        if (!episodes.isEmpty()) groups.append(episodes);
    }
    if (groups.isEmpty() || groups.size() > 128) { setStatus(T("Work.RuleFailed"), StatusKind::Error); return; }
    QDialog dialog(this);
    dialog.setWindowTitle(T("Work.ChapterRules"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* label = new QLabel(T("Work.RuleInfo").arg(groups.size()), &dialog);
    label->setWordWrap(true);
    layout->addWidget(label);
    auto* second = new QCheckBox(T("Work.RuleSecond"), &dialog);
    auto* middle = new QCheckBox(T("Work.RuleMiddle"), &dialog);
    auto* finalOp = new QCheckBox(T("Work.RuleFinalOP"), &dialog);
    auto* finalEd = new QCheckBox(T("Work.RuleFinalED"), &dialog);
    second->setChecked(true); middle->setChecked(true); finalOp->setChecked(true);
    for (auto* check : {second, middle, finalOp, finalEd}) layout->addWidget(check);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    const bool keepSecond = second->isChecked(), keepMiddle = middle->isChecked(),
        keepFinal = finalOp->isChecked(), keepEd = finalEd->isChecked();
    if (!keepSecond && !keepMiddle && !keepFinal && !keepEd) return;
    const auto apply = [this, groups, keepSecond, keepMiddle, keepFinal, keepEd](bool success, const QList<int>& finalEpisodes) {
        if (!success || (keepFinal && finalEpisodes.size() != groups.size())) {
            setStatus(T("Work.RuleFailed"), StatusKind::Error);
            return;
        }
        QStringList rules = settings_.chapterKeepRules.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        const int initial = rules.size();
        for (int g = 0; g < groups.size(); ++g) {
            const auto& paths = groups[g];
            for (int episode = 1; episode <= paths.size(); ++episode) {
                const unsigned mask = pld::ordinalKeepMask(episode, static_cast<int>(paths.size()),
                    keepSecond, keepMiddle, keepFinal, keepEd, keepFinal ? finalEpisodes[g] : 0);
                if (!mask) continue;
                QString path = QDir::cleanPath(paths[episode - 1]);
                if (path.contains(QLatin1Char(';')) || path.contains(QLatin1Char('|'))) {
                    setStatus(T("Work.RuleFailed"), StatusKind::Error); return;
                }
                QString rule = path + QLatin1Char('|') +
                    (mask == 3 ? QStringLiteral("OP,ED") : mask == 1 ? QStringLiteral("OP") : QStringLiteral("ED"));
                if (!rules.contains(rule, Qt::CaseInsensitive)) rules.append(rule);
            }
        }
        const QString merged = rules.join(QLatin1Char(';'));
        if (rules.size() > 128 || merged.size() > 8192) {
            setStatus(T("Work.RuleFailed"), StatusKind::Error); return;
        }
        settings_.chapterKeepRules = merged;
        seekPreview_->setChapterKeepRules(merged);
        saveSettings();
        setStatus(T("Work.RuleApplied").arg(rules.size() - initial), StatusKind::Success);
    };
    if (!keepFinal) { apply(true, {}); return; }
    auto* progress = new QProgressDialog(T("Work.RuleProbing"), T("Work.Cancel"), 0, 0, this);
    progress->setWindowModality(Qt::NonModal);
    progress->setAutoClose(false);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    QPointer<QProgressDialog> guard(progress);
    QPointer<SeekPreview> preview(seekPreview_);
    connect(progress, &QProgressDialog::canceled, this, [preview] { if (preview) preview->cancelLastOpenings(); });
    connect(seekPreview_, &QObject::destroyed, progress, &QProgressDialog::close);
    if (!seekPreview_->inspectLastOpenings(groups, [apply, guard](bool ok, const QList<int>& episodes) {
        if (guard) guard->deleteLater();
        apply(ok, episodes);
    })) {
        progress->deleteLater();
        setStatus(T("Work.RuleFailed"), StatusKind::Error);
        return;
    }
    progress->show();
}

void PlaylistDock::onContextMenu(const QPoint& pos) {
    if (!list_ || !model_) return;
    QMenu menu(this);
    const QModelIndex at = list_->indexAt(pos);
    const int idx = at.isValid() ? at.row() : -1;

    QMenu* section = &menu;
    auto add = [this, &section](const QString& icon, const QString& text, auto&& handler) {
        QAction* action =
            icon.isEmpty() ? section->addAction(text) : section->addAction(tintedIcon(icon), text);
        connect(action, &QAction::triggered, this, handler);
        return action;
    };


    if (idx >= 0)
        add(":/icons/play.svg", T("Menu.Play"), &PlaylistDock::onPlaySelected);
    menu.addSeparator();
    auto* workMenu = menu.addMenu(T("Work.Menu"));
    populateWorkMenu(*workMenu, idx);
    section = menu.addMenu(T("Menu.PlaylistManagement"));
    add(":/icons/folder-open.svg", T("Menu.OpenPlaylist"), &PlaylistDock::onOpenPlaylist);
    add(":/icons/save.svg", T("Menu.SavePlaylist"), &PlaylistDock::onSavePlaylist);
    auto* autoSave = section->addAction(T("Menu.AutoSavePlaylist"));
    autoSave->setCheckable(true);
    autoSave->setChecked(!externalAutosavePath_.isEmpty());
    connect(autoSave, &QAction::toggled, this, &PlaylistDock::setExternalAutosave);
    section = menu.addMenu(T("Menu.PlaybackQueue"));
    if (idx >= 0) {
        auto* nextAction = add(QString(), T("Menu.QueueNextItem"), [this, idx]() {
            if (engine_.queueNext(idx)) updateNowPlaying();
        });
        nextAction->setEnabled(playlist_.currentIndex() >= 0 && idx != playlist_.currentIndex() &&
                               (controller_.isPlaying() || controller_.isPaused()));
    }
    add(QString(), T("Menu.CancelNext"), [this]() {
        engine_.cancelQueuedNext();
        updateNowPlaying();
        snapshotStatus();
    })->setEnabled(engine_.hasQueuedNext());
    auto* editMenu = menu.addMenu(T("Menu.AddEdit"));
    section = editMenu;
    add(":/icons/plus.svg", T("Menu.AddFiles"), &PlaylistDock::onAddFiles);
    add(":/icons/download.svg", T("Menu.AddFolder"), &PlaylistDock::onAddFolder);
    if (idx >= 0) {
        add(QString(), T("Menu.ResetName"), [this, idx]() {
            if (idx < 0 || idx >= playlist_.size()) return;
            recordUndo(T("Edit.Rename"));
            playlist_.setTitle(idx, mediapath::fileStem(playlist_.items()[idx].path));
            engine_.invalidateWorkLayout();
            rebuildList();
            emitPlaylistChanged("renamed");
        });
        add(QString(), T("Menu.OpenFileLocation"), [this, idx]() {
            if (idx < 0 || idx >= playlist_.size()) return;
            const QString path = QString::fromStdString(playlist_.items()[idx].path);
            if (!QFileInfo(path).isAbsolute()) return;
#ifdef Q_OS_WIN
            QProcess::startDetached(QStringLiteral("explorer.exe"),
                                    {QStringLiteral("/select,"), QDir::toNativeSeparators(path)});
#else
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
        });
        add(QString(), T("Menu.CopyFilePath"), [this, idx]() {
            QStringList paths;
            auto rows = selectedRows();
            if (std::find(rows.begin(), rows.end(), idx) == rows.end()) rows = {idx};
            for (int row : rows)
                if (row >= 0 && row < playlist_.size())
                    paths << QDir::toNativeSeparators(QString::fromStdString(playlist_.items()[row].path));
            if (!paths.isEmpty()) QGuiApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
        });
    }
    add(QString(), T("Menu.ImportFromSource"), &PlaylistDock::onImportFromSource);
    add(QString(), T("Menu.FindMoved"), &PlaylistDock::onFindMoved);
    if (idx >= 0)
        add(":/icons/pencil.svg", T("Menu.Rename"), &PlaylistDock::onRename);
    auto* removeMenu = menu.addMenu(T("Menu.RemoveItems"));
    section = removeMenu;
    if (idx >= 0)
        add(":/icons/minus.svg", T("Menu.Remove"), &PlaylistDock::onRemove);
    auto* selectMenu = new QMenu(T("Menu.SelectItems"), &menu);
    section = selectMenu;
    add(QString(), T("Menu.SelectAllItems"), [this]() { list_->selectAll(); })->setEnabled(!playlist_.empty());
    add(QString(), T("Menu.InvertItemSelection"), [this]() {
        auto* selection = list_->selectionModel();
        if (!selection || model_->rowCount() <= 0) return;
        QItemSelection range(model_->index(0, 0), model_->index(model_->rowCount() - 1, 0));
        selection->select(range, QItemSelectionModel::Toggle | QItemSelectionModel::Rows);
    })->setEnabled(!playlist_.empty());
    add(QString(), T("Menu.ClearItemSelection"), [this]() { list_->clearSelection(); })->setEnabled(!selectedRows().empty());
    if (idx >= 0 && idx < playlist_.size()) {
        add(QString(), T("Menu.SelectSameFolder"), [this, idx]() {
            if (idx < 0 || idx >= playlist_.size()) return;
            auto* selection = list_->selectionModel();
            if (!selection) return;
            const QString folder = QDir::cleanPath(QFileInfo(QString::fromStdString(playlist_.items()[idx].path)).path());
            QItemSelection matches;
            for (int row = 0; row < playlist_.size(); ++row) {
                const QString other = QDir::cleanPath(QFileInfo(QString::fromStdString(playlist_.items()[row].path)).path());
                if (other == folder) matches.select(model_->index(row, 0), model_->index(row, 0));
            }
            selection->select(matches, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        });
    }
    add(QString(), T("Menu.SelectPlaying"), [this]() {
        const int row = playlist_.currentIndex();
        if (row < 0 || row >= playlist_.size() || !list_ || !model_) return;
        if (list_->isRowHidden(row) && filterEdit_) filterEdit_->clear();
        const auto index = model_->index(row, 0);
        if (auto* sel = list_->selectionModel())
            sel->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        list_->scrollTo(index, QAbstractItemView::PositionAtCenter);
    })->setEnabled(playlist_.currentIndex() >= 0);
    section = removeMenu;
    add(QString(), T("Menu.RemoveUnselected"), [this]() {
        const auto selected = selectedRows();
        if (selected.empty()) return;
        std::vector<int> rows;
        for (int row = 0; row < playlist_.size(); ++row)
            if (!std::binary_search(selected.begin(), selected.end(), row)) rows.push_back(row);
        removeRows(std::move(rows));
    })->setEnabled(!selectedRows().empty() && selectedRows().size() < static_cast<size_t>(playlist_.size()));
    add(QString(), T("Menu.RemoveAllItems"), [this]() {
        std::vector<int> rows;
        rows.reserve(playlist_.size());
        for (int row = 0; row < playlist_.size(); ++row) rows.push_back(row);
        removeRows(std::move(rows));
    })->setEnabled(!playlist_.empty());
    add(QString(), T("Menu.RemoveMissingItems"), [this]() {
        // Only remove entries already marked missing by the scanner.
        // Never remove the active clip or files on unavailable volumes.
        std::vector<int> rows;
        const int current = playlist_.currentIndex();
        for (int row = 0; row < playlist_.size(); ++row) {
            if (row == current) continue;
            const QString path = QString::fromStdString(playlist_.items()[row].path);
            const auto cached = existsCache_.constFind(path);
            if (cached == existsCache_.constEnd() || cached.value()) continue;
            const QFileInfo fi(path);
            if (!fi.isAbsolute() || fi.exists()) continue;
            const QStorageInfo volume(fi.absolutePath());
            if (!volume.isValid() || !volume.isReady()) continue;
            rows.push_back(row);
        }
        if (rows.empty()) { setStatus(T("Status.AllFilesPresent"), StatusKind::Info); return; }
        removeRows(std::move(rows));
    })->setEnabled(!playlist_.empty());
    add(QString(), T("Menu.RemoveDuplicateItems"), [this]() {
        std::set<std::string> seen;
        const int current = playlist_.currentIndex();
        if (current >= 0 && current < playlist_.size()) seen.insert(mediapath::duplicatePathKey(playlist_.items()[current].path));
        std::vector<int> rows;
        for (int row = 0; row < playlist_.size(); ++row) {
            if (row == current) continue;
            if (!seen.insert(mediapath::duplicatePathKey(playlist_.items()[row].path)).second) rows.push_back(row);
        }
        removeRows(std::move(rows));
    })->setEnabled(playlist_.size() > 1);

    section = &menu;
    // Reorder by original row identity, including duplicate paths.
    auto applyOrder = [this](const std::vector<int>& order) {
        const int n = playlist_.size();
        if (order.size() != static_cast<size_t>(n)) return;
        bool changed = false;
        for (int i = 0; i < n; ++i) if (order[i] != i) { changed = true; break; }
        if (!changed) return;
        const auto selected = selectedRows();
        const int oldCurrent = playlist_.currentIndex();
        const int oldFocus = list_->currentIndex().row();
        int current = -1, focus = -1;
        std::vector<PlaylistItem> items;
        items.reserve(n);
        QItemSelection restored;
        for (int i = 0; i < n; ++i) {
            items.push_back(playlist_.items()[order[i]]);
            if (order[i] == oldCurrent) current = i;
            if (order[i] == oldFocus) focus = i;
        }
        recordUndo(T("Edit.Reorder"));
        playlist_.setItems(std::move(items));
        playlist_.setCurrent(current);
        engine_.playlistChanged();
        rebuildList();
        if (auto* selection = list_->selectionModel()) {
            for (int i = 0; i < n; ++i)
                if (std::binary_search(selected.begin(), selected.end(), order[i]))
                    restored.select(model_->index(i, 0), model_->index(i, 0));
            selection->select(restored, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            if (focus >= 0) selection->setCurrentIndex(model_->index(focus, 0), QItemSelectionModel::NoUpdate);
        }
        updateNowPlaying();
        emitPlaylistChanged("reordered");
    };
    auto moveItems = [this, idx, applyOrder](int where) {
        auto selected = selectedRows();
        if (idx >= 0 && !std::binary_search(selected.begin(), selected.end(), idx)) selected = {idx};
        if (selected.empty()) return;
        const int current = playlist_.currentIndex();
        if (where == 2 && (current < 0 || std::binary_search(selected.begin(), selected.end(), current))) return;
        std::vector<int> order;
        order.reserve(playlist_.size());
        if (where == 0) order.insert(order.end(), selected.begin(), selected.end());
        for (int i = 0; i < playlist_.size(); ++i) {
            if (std::binary_search(selected.begin(), selected.end(), i)) continue;
            order.push_back(i);
            if (where == 2 && i == current) order.insert(order.end(), selected.begin(), selected.end());
        }
        if (where == 1) order.insert(order.end(), selected.begin(), selected.end());
        applyOrder(order);
    };
    if (idx >= 0) {
        auto* moveMenu = editMenu->addMenu(T("Menu.MoveItems"));
        connect(moveMenu->addAction(T("Btn.Up")), &QAction::triggered, this, &PlaylistDock::onUp);
        connect(moveMenu->addAction(T("Btn.Down")), &QAction::triggered, this, &PlaylistDock::onDown);
        connect(moveMenu->addAction(T("Menu.MoveFirst")), &QAction::triggered, this, [moveItems]() { moveItems(0); });
        connect(moveMenu->addAction(T("Menu.MoveLast")), &QAction::triggered, this, [moveItems]() { moveItems(1); });
        auto* below = moveMenu->addAction(T("Menu.MoveBelowCurrent"));
        below->setEnabled(playlist_.currentIndex() >= 0 && idx != playlist_.currentIndex());
        connect(below, &QAction::triggered, this, [moveItems]() { moveItems(2); });
    }
    auto* sortMenu = menu.addMenu(T("Menu.SortItems"));
    sortMenu->setEnabled(playlist_.size() > 1);
    auto* descending = sortMenu->addAction(T("Menu.SortDescending"));
    descending->setCheckable(true);
    descending->setChecked(sortDescending_);
    connect(descending, &QAction::toggled, this, [this](bool checked) { sortDescending_ = checked; });
    sortMenu->addSeparator();
    auto sortItems = [this, applyOrder](int mode) {
        std::vector<int> order(playlist_.size());
        std::iota(order.begin(), order.end(), 0);
        auto targetRows = selectedRows();
        if (targetRows.size() < 2) targetRows = order;
        auto sorted = targetRows;
        const auto& items = playlist_.items();
        if (mode == 0) std::reverse(sorted.begin(), sorted.end());
        else if (mode == 2) std::shuffle(sorted.begin(), sorted.end(), rng_);
        else if (mode == 5) {
            // Query only the selected rows (or the existing list), once per path.
            // Unknown dates stay at the end; equal dates keep their original order.
            QHash<QString, QDateTime> dates;
            for (int row : targetRows) {
                const auto path = QString::fromStdString(items[row].path);
                if (!dates.contains(path)) dates.insert(path, QFileInfo(path).lastModified());
            }
            std::stable_sort(sorted.begin(), sorted.end(), [&](int a, int b) {
                const auto x = dates.value(QString::fromStdString(items[a].path));
                const auto y = dates.value(QString::fromStdString(items[b].path));
                if (!x.isValid()) return false;
                if (!y.isValid()) return true;
                return sortDescending_ ? x > y : x < y;
            });
        }
        else {
            // Compute names and directories once; never scan the filesystem.
            std::vector<QString> keys;
            if (mode != 3) {
                keys.reserve(items.size());
                for (const auto& item : items) {
                    const QFileInfo fi(QString::fromStdString(item.path));
                    keys.push_back(mode == 4 ? fi.path() : mode == 6 ? QString::fromStdString(item.title) : fi.fileName());
                }
            }
            QCollator collator;
            collator.setNumericMode(true);
            collator.setCaseSensitivity(Qt::CaseInsensitive);
            std::stable_sort(sorted.begin(), sorted.end(), [&](int a, int b) {
                if (mode == 3) {
                    const auto x = items[a].durationMs, y = items[b].durationMs;
                    if (x < 0) return false;
                    if (y < 0) return true;
                    return sortDescending_ ? x > y : x < y;
                }
                const int cmp = collator.compare(keys[a], keys[b]);
                return sortDescending_ ? cmp > 0 : cmp < 0;
            });
        }
        for (size_t i = 0; i < targetRows.size(); ++i) order[targetRows[i]] = sorted[i];
        applyOrder(order);
    };
    const char* sortKeys[] = {"Menu.SortReverse", "Menu.SortFilename", "Menu.SortRandom", "Menu.SortDuration", "Menu.SortFolder", "Menu.SortModified", "Menu.SortTitle"};
    for (int i = 0; i < 7; ++i)
        connect(sortMenu->addAction(T(sortKeys[i])), &QAction::triggered, this, [sortItems, i]() { sortItems(i); });
    // Work shuffle is an explicit selected-range edit, not a playback end mode.
    // Reuse the original row-identity reorder path (Undo, playback cursor, and
    // selection) instead of sorting by title or rebuilding the playback engine.
    auto* workShuffle = sortMenu->addAction(T("Menu.SortRandomWorks"));
    workShuffle->setEnabled(selectedRows().size() >= 2);
    connect(workShuffle, &QAction::triggered, this, [this, applyOrder]() {
        const auto rows = selectedRows();
        if (rows.size() < 2) return;
        const auto order = pld::shuffledSelectedWorks(
            pld::classifyWorkRows(playlist_.items()), rows, rng_);
        bool changed = false;
        for (size_t row = 0; row < order.size(); ++row)
            if (order[row] != static_cast<int>(row)) { changed = true; break; }
        if (!changed) {
            setStatus(T("Status.NoWorkShuffle"), StatusKind::Info);
            return;
        }
        applyOrder(order);
    });
    menu.addMenu(selectMenu);
    menu.addSeparator();
    // Reuse the same clipboard handlers as the playlist keyboard shortcuts.
    const auto clipboardType = QStringLiteral("application/x-playlist-deck-items+json");
    add(QString(), T("Menu.CopyItems"), [this, idx]() { copyPlaylistItems(idx); })
        ->setEnabled(idx >= 0 || !selectedRows().empty());
    auto* paste = add(QString(), T("Menu.PasteItems"), [this]() { pastePlaylistItems(); });
    const auto* clipboard = QGuiApplication::clipboard()->mimeData();
    paste->setEnabled(clipboard && clipboard->hasFormat(clipboardType));

    add(QString(), T("Menu.PasteBelow"), [this, idx]() { pastePlaylistItems(idx + 1); })
        ->setEnabled(idx >= 0 && clipboard && clipboard->hasFormat(clipboardType));
    menu.addSeparator();
    add(":/icons/refresh.svg", T("Menu.GetDurations"), [this]() {
        rescanAll(true);
        setStatus(T("Status.Rechecking"), StatusKind::Info);
    })->setEnabled(!playlist_.empty());
    if (idx >= 0) {
        add(QString(), T("Menu.ItemInformation"), [this, idx]() {
            if (idx < 0 || idx >= playlist_.size()) return;
            const auto& item = playlist_.items()[idx];
            QDialog dialog(this);
            dialog.setWindowTitle(T("Menu.ItemInformation"));
            auto* layout = new QVBoxLayout(&dialog);
            auto* info = new QLabel(&dialog);
            info->setTextFormat(Qt::PlainText);
            info->setWordWrap(true);
            info->setTextInteractionFlags(Qt::TextSelectableByMouse);
            info->setText(T("Info.Filename") + QStringLiteral(": ") +
                QFileInfo(QString::fromStdString(item.path)).fileName() +
                QStringLiteral("\n\n") + T("Info.Path") + QStringLiteral(": ") +
                QDir::toNativeSeparators(QString::fromStdString(item.path)) +
                QStringLiteral("\n\n") + T("Info.Duration") + QStringLiteral(": ") +
                (item.durationMs >= 0 ? QString::fromStdString(formatDuration(item.durationMs)) : T("Info.Unknown")));
            layout->addWidget(info);
            auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            layout->addWidget(buttons);
            dialog.resize(440, 180);
            dialog.exec();
        });
    }
    add(":/icons/refresh.svg", T("Menu.Recheck"), &PlaylistDock::onRecheckFiles);
    menu.addSeparator();
    add(QString(), T("Menu.Undo"), &PlaylistDock::onUndo)->setEnabled(history_.canUndo());
    add(QString(), T("Menu.Redo"), &PlaylistDock::onRedo)->setEnabled(history_.canRedo());
    menu.addSeparator();
    auto* modeMenu = menu.addMenu(T("OnEnd.Label"));
    for (const auto& m : pld::kEndModes) {
        auto* action = modeMenu->addAction(T(m.key));
        action->setCheckable(true);
        action->setChecked(engine_.mode() == m.mode);
        action->setToolTip(T(m.tipKey));
        connect(action, &QAction::triggered, this, [this, mode = m.mode]() { wsSetMode(static_cast<int>(mode)); });
    }
    auto* statusPositionMenu = menu.addMenu(T("Settings.StreamStatusPosition"));
    const auto addStatusPosition = [this, statusPositionMenu](const QString& name, bool adjacent) {
        auto* action = statusPositionMenu->addAction(name);
        action->setCheckable(true);
        action->setChecked(settings_.streamStatusByProfile == adjacent);
        connect(action, &QAction::triggered, this, [this, adjacent]() {
            if (obsShutdown_ || settings_.streamStatusByProfile == adjacent) return;
            settings_.streamStatusByProfile = adjacent;
            applyStreamStatusPlacement();
            saveSettings();
        });
    };
    addStatusPosition(T("Settings.StreamStatusRight"), false);
    addStatusPosition(T("Settings.StreamStatusByProfile"), true);
    // Menus can consume mouse presses on embedded sliders, especially in a
    // submenu. Complete the menu selection before opening the real control.
    auto* opacityAction = menu.addAction(T("Settings.PlaylistOpacity"));
    auto* dock = qobject_cast<QDockWidget*>(parentWidget());
    opacityAction->setEnabled(dock && dock->isFloating() && dock->isWindow());
    add(":/icons/settings.svg", T("Menu.OpenSettings"), &PlaylistDock::onOpenSettings);
    const auto* chosen = menu.exec(list_->viewport()->mapToGlobal(pos));
    if (chosen != opacityAction || obsShutdown_) return;
    dock = qobject_cast<QDockWidget*>(parentWidget());
    if (!dock || !dock->isFloating() || !dock->isWindow()) return;

    QDialog dialog(this);
    dialog.setWindowTitle(T("Settings.PlaylistOpacity"));
    dialog.setWindowModality(Qt::WindowModal);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);
    auto* opacityRow = new QHBoxLayout();
    opacityRow->setSpacing(8);
    auto* slider = new QSlider(Qt::Horizontal, &dialog);
    slider->setRange(30, 100);
    slider->setSingleStep(1);
    slider->setPageStep(5);
    slider->setMinimumWidth(200);
    slider->setMinimumHeight(24);
    const int savedOpacity = settings_.floatingOpacity;
    slider->setValue(savedOpacity);
    slider->setAccessibleName(T("Settings.PlaylistOpacity"));
    slider->setStyleSheet(opacitySliderSheet(QApplication::palette()));
    auto* percent = new QLabel(QString::number(slider->value()) + QStringLiteral("%"), &dialog);
    percent->setFixedWidth(percent->fontMetrics().horizontalAdvance(QStringLiteral("100%")) + 4);
    percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    opacityRow->addWidget(slider, 1, Qt::AlignVCenter);
    opacityRow->addWidget(percent, 0, Qt::AlignVCenter);
    layout->addLayout(opacityRow);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    connect(slider, &QSlider::valueChanged, &dialog, [this, percent](int value) {
        if (obsShutdown_) return;
        settings_.floatingOpacity = value;
        percent->setText(QString::number(value) + QStringLiteral("%"));
        applyPlaylistBackground();
    });
    dialog.exec();
    // Closing the adjustment commits the live value once, like the old control.
    if (!obsShutdown_ && savedOpacity != settings_.floatingOpacity) saveSettings();
}

void PlaylistDock::onPlaySelected() {
    if (!list_) return;
    const QModelIndex index = list_->currentIndex();
    if (index.isValid()) playIndex(index.row());
}

void PlaylistDock::onTogglePlayPause() {
    sceneResume_.cancelHold();
    recordPlayback(true);
    // Predict the requested state before asking OBS to change it. OBS media
    // state can lag the UI event, so paint the button from intent immediately.
    const bool requestPause = controller_.isPlaying();
    if (!requestPause) engine_.resumeAfterStop();
    controller_.togglePlayPause();
    setTransportIconState(requestPause);
    // Reconcile with OBS after its media thread has applied the request.
    QTimer::singleShot(kDurationRetryMs, this, [this]() { updateTransportIcons(); });
}

void PlaylistDock::onStop() {
    sceneResume_.reset();
    recordPlayback(true);
    if (seek_) static_cast<SeekSlider*>(seek_)->clearPending();
    stagePauseWanted_ = false;
    engine_.stop();
    updateTransportIcons();
}

void PlaylistDock::onToggleMonitoring() {
    if (!controller_.isBound()) return;
    const bool requested = !controller_.monitoringEnabled();
    controller_.setMonitoringEnabled(requested);
    const bool actual = controller_.monitoringEnabled();
    updateMuteButton();
    blog(actual == requested ? LOG_INFO : LOG_WARNING,
         "[obs-playlist-deck] monitor source='%s' requested=%d actual=%d",
         controller_.boundName().c_str(), int(requested), int(actual));
    if (actual != requested) setStatus(T("Status.MonitorFailed"), StatusKind::Error);
}

void PlaylistDock::onToggleMute() {
    if (!controller_.isBound()) {
        setStatus(T("Status.NoSourceConfigured"), StatusKind::Error);
        updateMuteButton();
        return;
    }
    const bool requested = !controller_.isMuted();
    controller_.setMuted(requested);
    const bool actual = controller_.isMuted();
    updateMuteButton();
    snapshotStatus();
    blog(actual == requested ? LOG_INFO : LOG_WARNING,
         "[obs-playlist-deck] mute source='%s' requested=%d actual=%d",
         controller_.boundName().c_str(), int(requested), int(actual));
    if (actual != requested)
        setStatus(T("Status.MuteFailed"), StatusKind::Error);
}

void PlaylistDock::onMuteChanged(bool muted) {
    if (obsShutdown_ || !controller_.isBound()) return;
    // A queued notification can belong to a previous source or toggle.
    if (muted != controller_.isMuted()) { updateMuteButton(); return; }
    updateMuteButton();
    setStatus(muted ? T("Status.Muted") : T("Status.Unmuted"), StatusKind::Info);
    obs_data_t* d = obs_data_create();
    obs_data_set_bool(d, "muted", muted);
    pld::emitVendorEvent("mute-changed", d);
    obs_data_release(d);
    snapshotStatus();
}

// NF-8. The button for the moment something is on air that should not be.
// Stopping is not enough on its own: a stopped media source holds its last
// frame, so the deck also cuts to a scene the operator nominated.
void PlaylistDock::onPanic() {
    sceneResume_.reset();
    recordPlayback(true);
    stagePauseWanted_ = false;
    engine_.stop(); // cancels pending stage and ignores late end notifications
    updateTransportIcons();

    if (settings_.panicScene.isEmpty()) {
        setStatus(T("Status.PanicStopped"), StatusKind::Warning);
        return;
    }
    obs_source_t* scene = obs_get_source_by_name(settings_.panicScene.toUtf8().constData());
    if (!scene) {
        setStatus(T("Status.PanicSceneMissing").arg(settings_.panicScene), StatusKind::Error);
        return;
    }
    obs_frontend_set_current_scene(scene);
    obs_source_release(scene);
    setStatus(T("Status.Panic").arg(settings_.panicScene), StatusKind::Warning);
}

void PlaylistDock::onSeekReleased() {
    if (!seek_ || playlist_.currentIndex() < 0) return;
    const long long dur = controller_.currentDurationMs();
    if (dur <= 0) return;
    const long long target = dur * seek_->sliderPosition() / 1000;
    if (controller_.seekMs(target)) {
        static_cast<SeekSlider*>(seek_)->expectPosition(target);
        timeLabel_->setText(seekTimeText(target, dur));
    }
}

// ---- Playlist library ----------------------------------------------------

void PlaylistDock::loadLibrary() {
    LibraryData data = store_.loadLibrary();
    if (data.fromNewerVersion) {
        setStatus(T("Status.LibraryReset"), StatusKind::Warning);
    } else if (data.ok) {
        library_.setEntries(std::move(data.entries), data.active);
        if (data.migrated) setStatus(T("Status.LibraryMigrated"), StatusKind::Info);
    }
    updatePlaylistCombo();
    activateLibraryEntry(library_.activeIndex());
    // One copy of how the library looked when this session started, before any
    // edit of this run can spoil it.
    store_.backupLibrary(/*force=*/true);
}

void PlaylistDock::commitToLibrary() {
    flushExternalAutosave();
    library_.setActiveItems(playlist_.items());
}

void PlaylistDock::activateLibraryEntry(int index) {
    stopExternalAutosave();
    recordPlayback();
    library_.setActive(index);
    const auto& entry = library_.active();
    QStringList toScan;
    for (const auto& it : entry.items) toScan << QString::fromStdString(it.path);
    engine_.cancelStage();
    engine_.cancelQueuedNext();
    stagePauseWanted_ = false;
    playlist_.setItems(entry.items);
    std::vector<std::string> savedOrder;
    for (const auto& value : settings_.workOrders.value(QString::fromStdString(entry.name)).toArray())
        if (value.isString()) savedOrder.push_back(value.toString().toStdString());
    engine_.restoreWorkOrder(std::move(savedOrder));
    engine_.setStopAfterWork(false);
    engine_.playlistChanged();
    history_.clear(); // undo does not reach across playlists
    existsCache_.clear();
    lastScheduleFiredMs_ = -1;
    rebuildList();
    if (loadedLabel_) {
        const QString path = QString::fromStdString(entry.sourcePath);
        if (path.isEmpty()) {
            loadedLabel_->setText(T("NoPlaylist"));
            loadedLabel_->setToolTip("");
        } else {
            loadedLabel_->setText(T("Loaded").arg(QFileInfo(path).fileName()));
            loadedLabel_->setToolTip(path);
        }
    }
    updateNowPlaying();
    emitPlaylistChanged("switched");
    applyWatchFolder();
    startScan(toScan, /*replacesPlaylist=*/true);
}

void PlaylistDock::updatePlaylistCombo() {
    if (!playlistCombo_) return;
    switchingPlaylist_ = true;
    playlistCombo_->blockSignals(true);
    playlistCombo_->clear();
    for (const auto& entry : library_.entries()) {
        QString label = QString::fromStdString(entry.name);
        // The two properties that make a playlist act on its own are worth
        // seeing in the picker, not only in its dialog.
        if (!entry.watchFolder.empty()) label += QStringLiteral(" \u25CF");
        if (entry.scheduledStartMs >= 0) label += QStringLiteral(" \u23F1");
        playlistCombo_->addItem(label);
    }
    int popupWidth = 0;
    for (int i = 0; i < playlistCombo_->count(); ++i)
        popupWidth = std::max(popupWidth, playlistCombo_->fontMetrics().horizontalAdvance(playlistCombo_->itemText(i)));
    playlistCombo_->view()->setMinimumWidth(popupWidth + 48);
    playlistCombo_->setCurrentIndex(library_.activeIndex());
    playlistCombo_->blockSignals(false);
    switchingPlaylist_ = false;
}

void PlaylistDock::onPlaylistSelected(int index) {
    if (switchingPlaylist_ || index < 0 || index == library_.activeIndex()) return;
    commitToLibrary();
    activateLibraryEntry(index);
    saveLibraryNow();
    setStatus(T("Status.PlaylistSwitched").arg(QString::fromStdString(library_.active().name)),
              StatusKind::Info);
}

void PlaylistDock::onPlaylistMenu() {
    QMenu menu(this);
    auto add = [this, &menu](const QString& text, auto&& handler) {
        QAction* action = menu.addAction(text);
        connect(action, &QAction::triggered, this, handler);
        return action;
    };

    add(T("Menu.PlaylistNew"), [this]() {
        commitToLibrary();
        const int index = library_.add(std::string());
        updatePlaylistCombo();
        activateLibraryEntry(index);
        saveLibraryNow();
    });
    add(T("Menu.PlaylistRename"), [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, T("Dlg.PlaylistRename"), T("Dlg.PlaylistName"), QLineEdit::Normal,
            QString::fromStdString(library_.active().name), &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        const QString oldName = QString::fromStdString(library_.active().name);
        library_.rename(library_.activeIndex(), name.trimmed().toStdString());
        const QString newName = QString::fromStdString(library_.active().name);
        if (oldName != newName && settings_.workOrders.contains(oldName)) {
            const auto order = settings_.workOrders.take(oldName);
            settings_.workOrders.insert(newName, order);
            saveSettings();
        }
        updatePlaylistCombo();
        saveLibraryNow();
        snapshotStatus(); // GetStatus reports the playlist's name
        emitPlaylistChanged("playlist-renamed");
    });
    add(T("Menu.PlaylistDuplicate"), [this]() {
        commitToLibrary();
        const int index = library_.duplicate(library_.activeIndex());
        if (index < 0) return;
        updatePlaylistCombo();
        activateLibraryEntry(index);
        saveLibraryNow();
    });
    add(T("Menu.PlaylistDelete"), [this]() {
        const QString name = QString::fromStdString(library_.active().name);
        commitToLibrary();
        stopExternalAutosave();
        library_.remove(library_.activeIndex());
        updatePlaylistCombo();
        activateLibraryEntry(library_.activeIndex());
        saveLibraryNow();
        setStatus(T("Status.PlaylistDeleted").arg(name), StatusKind::Info);
    });
    menu.addSeparator();
    add(T("Menu.PlaylistProperties"), &PlaylistDock::onPlaylistProperties);
    menu.exec(QCursor::pos());
}

// Watch folder and scheduled start belong to one playlist, not to the deck, so
// they are edited where the playlist is — and in a dialog, because a narrow
// dock has no room for two more rows nobody looks at during a show.
void PlaylistDock::onPlaylistProperties() {
    QDialog dlg(this);
    dlg.setWindowTitle(T("Dlg.PlaylistProps"));
    auto* form = new QFormLayout(&dlg);

    auto* watchEdit = new QLineEdit(QString::fromStdString(library_.active().watchFolder));
    watchEdit->setPlaceholderText(T("Props.WatchNone"));
    auto* browse = new QPushButton(T("Btn.Browse"));
    auto* watchRow = new QHBoxLayout();
    watchRow->addWidget(watchEdit, 1);
    watchRow->addWidget(browse);
    connect(browse, &QPushButton::clicked, &dlg, [this, watchEdit, &dlg]() {
        const QString dir =
            QFileDialog::getExistingDirectory(&dlg, T("Dlg.AddFolder"), watchEdit->text());
        if (!dir.isEmpty()) watchEdit->setText(dir);
    });
    form->addRow(new QLabel(T("Props.WatchFolder")), watchRow);
    auto* watchHint = new QLabel(T("Props.WatchHint"));
    watchHint->setWordWrap(true);
    form->addRow(watchHint);

    auto* scheduleChk = new QCheckBox(T("Props.Schedule"));
    auto* scheduleEdit = new QDateTimeEdit();
    scheduleEdit->setDisplayFormat("yyyy-MM-dd HH:mm:ss");
    scheduleEdit->setCalendarPopup(true);
    const long long start = library_.active().scheduledStartMs;
    scheduleChk->setChecked(start >= 0);
    scheduleEdit->setEnabled(start >= 0);
    scheduleEdit->setDateTime(start >= 0 ? QDateTime::fromMSecsSinceEpoch(start)
                                         : QDateTime::currentDateTime().addSecs(300));
    connect(scheduleChk, &QCheckBox::toggled, scheduleEdit, &QWidget::setEnabled);
    form->addRow(scheduleChk, scheduleEdit);
    auto* scheduleHint = new QLabel(T("Props.ScheduleHint"));
    scheduleHint->setWordWrap(true);
    form->addRow(scheduleHint);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;

    auto& entry = library_.mutableActive();
    entry.watchFolder = watchEdit->text().trimmed().toStdString();
    entry.scheduledStartMs =
        scheduleChk->isChecked() ? scheduleEdit->dateTime().toMSecsSinceEpoch() : -1;
    lastScheduleFiredMs_ = -1; // a new time is a new appointment
    applyWatchFolder();
    updatePlaylistCombo();
    updateNowPlaying();
    saveLibraryNow();
    setStatus(T("Settings.Saved"), StatusKind::Success);
}

void PlaylistDock::applyWatchFolder() {
    if (!watcher_) return;
    const QStringList watched = watcher_->directories();
    if (!watched.isEmpty()) watcher_->removePaths(watched);
    const QString folder = QString::fromStdString(library_.active().watchFolder);
    if (folder.isEmpty()) return;
    if (!QFileInfo(folder).isDir()) {
        // A folder on a disk that is not mounted is worth saying out loud; it is
        // not worth refusing to work over.
        setStatus(T("Status.WatchMissing").arg(folder), StatusKind::Warning);
        return;
    }
    watcher_->addPath(folder);
    // Pick up whatever landed there while the deck was not watching.
    scanWatchFolder();
}

void PlaylistDock::onWatchedFolderChanged() {
    if (obsShutdown_) return;
    if (watchTimer_) watchTimer_->start();
}

void PlaylistDock::scanWatchFolder() {
    if (obsShutdown_) return;
    const QString folder = QString::fromStdString(library_.active().watchFolder);
    if (folder.isEmpty()) return;
    const QStringList found = mediaFilesIn(folder, /*recursive=*/false);
    if (found.isEmpty()) return;

    std::set<std::string> known;
    for (const auto& it : playlist_.items()) known.insert(mediapath::duplicatePathKey(it.path));
    QStringList fresh;
    for (const QString& path : found)
        if (!known.count(mediapath::duplicatePathKey(path.toStdString()))) fresh << path;
    if (fresh.isEmpty()) return;

    addPaths(fresh);
    setStatus(T("Status.WatchAdded").arg(fresh.size()), StatusKind::Success);
}

// NF-6. The deck starting on its own is the one thing that must never be a
// surprise, which is why the card counts down to it out loud first.
void PlaylistDock::checkSchedule() {
    const long long start = library_.active().scheduledStartMs;
    if (start < 0) return;
    const long long now = QDateTime::currentMSecsSinceEpoch();
    if (!pld::shouldFireSchedule(start, now, lastScheduleFiredMs_, kScheduleWarnSeconds)) return;
    lastScheduleFiredMs_ = start;
    if (playlist_.empty()) {
        setStatus(T("Status.ScheduleEmpty"), StatusKind::Warning);
        return;
    }
    setStatus(T("Status.ScheduleFired"), StatusKind::Success);
    playIndex(playlist_.currentIndex() >= 0 ? playlist_.currentIndex() : 0);
}

void PlaylistDock::saveLibrarySoon() {
    if (!libraryTimer_ || obsShutdown_) return;
    libraryTimer_->start();
}

void PlaylistDock::saveLibraryNow() {
    if (obsShutdown_) return;
    if (libraryTimer_) libraryTimer_->stop();
    commitToLibrary();
    if (store_.saveLibrary(library_.entries(), library_.activeIndex()))
        store_.backupLibrary();
    else {
        blog(LOG_ERROR, "[obs-playlist-deck] library save failed");
        setStatus(T("Status.CannotWrite"), StatusKind::Error);
    }
}

// ---- Remote control (obs-websocket vendor) -------------------------------

void PlaylistDock::wsNext() { onNext(); }
void PlaylistDock::wsPrev() { onPrev(); }
void PlaylistDock::wsStop() { onStop(); }
void PlaylistDock::wsPlayPause() { onTogglePlayPause(); }
void PlaylistDock::wsPlayIndex(int index) {
    if (index >= 0 && index < playlist_.size()) playIndex(index);
}
void PlaylistDock::wsLoad(const QString& path) {
    if (loadPlaylistFile(path)) setLoadedPlaylist(path);
}
void PlaylistDock::wsSetMode(int mode) {
    if (!pld::isValidEndMode(mode)) return;
    engine_.setMode(pld::endModeFromInt(mode));
    if (endCombo_) {
        const int idx = endCombo_->findData(mode);
        // The combo's own signal would set the mode again, harmlessly, but the
        // engine is the one that decides — the widget only reflects it.
        if (idx >= 0) endCombo_->setCurrentIndex(idx);
    }
    if (settings_.workShowOrder || engine_.workShuffleActive()) rebuildList();
    saveSettings();
    updateNowPlaying();
    snapshotStatus();
}
void PlaylistDock::wsSeek(int ms) {
    if (seek_) static_cast<SeekSlider*>(seek_)->clearPending();
    if (controller_.seekMs(ms)) onTick();
}
void PlaylistDock::wsClear() { onClear(); }
void PlaylistDock::wsAddPaths(const QStringList& paths) { addPaths(paths); }
void PlaylistDock::wsSetMute(bool muted) { controller_.setMuted(muted); }
void PlaylistDock::wsToggleMute() { onToggleMute(); }
void PlaylistDock::wsSave(const QString& path) {
    if (path.isEmpty()) return;
    if (writePlaylistTo(path)) {
        setLoadedPlaylist(path);
        setStatus(T("Status.Saved").arg(QFileInfo(path).fileName()), StatusKind::Success);
    } else {
        setStatus(T("Status.CannotWrite"), StatusKind::Error);
    }
}
void PlaylistDock::wsMove(int from, int to) {
    // An out-of-range request changes nothing, so it leaves no undo step behind.
    auto before = playlist_.items();
    const int current = playlist_.currentIndex();
    if (!playlist_.move(from, to)) return;
    history_.push(std::move(before), current, T("Edit.Move").toStdString());
    if (undoBtn_) undoBtn_->setEnabled(true);
    engine_.playlistChanged();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("moved");
}
void PlaylistDock::wsRemove(int index) { removeRows({index}); }
void PlaylistDock::wsSwitchPlaylist(const QString& name) {
    const int index = library_.indexOfName(name.toStdString());
    if (index < 0 || index == library_.activeIndex()) return;
    commitToLibrary();
    activateLibraryEntry(index);
    updatePlaylistCombo();
    saveLibraryNow();
}
void PlaylistDock::wsPanic() { onPanic(); }

DeckStatus PlaylistDock::status() const {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return snapshot_;
}

void PlaylistDock::snapshotStatus() {
    DeckStatus s;
    s.count = playlist_.size();
    s.currentIndex = playlist_.currentIndex();
    if (const auto* it = playlist_.current()) {
        s.currentTitle = QString::fromStdString(it->title);
        s.currentPath = QString::fromStdString(it->path);
    }
    s.positionMs = controller_.currentTimeMs();
    s.durationMs = controller_.currentDurationMs();
    s.playing = controller_.isPlaying();
    s.paused = controller_.isPaused();
    s.sourceBound = controller_.isBound();
    s.muted = s.sourceBound && controller_.isMuted();
    s.sourceName = QString::fromStdString(controller_.boundName());
    s.mode = static_cast<int>(engine_.mode());
    for (const auto& m : pld::kEndModes)
        if (m.mode == engine_.mode())
            s.modeName = QString::fromUtf8(m.key).mid(6); // drop "OnEnd."
    s.playlistName = QString::fromStdString(library_.active().name);
    s.playlistIndex = library_.activeIndex();
    for (const auto& entry : library_.entries())
        s.playlists << QString::fromStdString(entry.name);
    s.scheduledStartMs = library_.active().scheduledStartMs;
    s.upNextIndex = engine_.upNextIndex();
    if (s.upNextIndex >= 0 && s.upNextIndex < s.count)
        s.upNextTitle = QString::fromStdString(playlist_.items()[s.upNextIndex].title);
    else
        s.upNextIndex = -1;
    s.totalDurationMs = playlist_.totalDurationMs();
    s.unknownDurationCount = playlist_.unknownDurationCount();
    s.items.reserve(playlist_.size());
    for (const auto& it : playlist_.items())
        s.items.append({QString::fromStdString(it.title), QString::fromStdString(it.path),
                        it.durationMs});

    std::lock_guard<std::mutex> lock(snapshotMutex_);
    snapshot_ = std::move(s);
}

void PlaylistDock::snapshotPlayback(long long position, long long duration, bool playing, bool paused) {
    // Publish the same tick sample used by the UI and vendor event.
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    snapshot_.positionMs = position;
    snapshot_.durationMs = duration;
    snapshot_.playing = playing;
    snapshot_.paused = paused;
}

void PlaylistDock::emitVendorItemStarted() {
    const auto* it = playlist_.current();
    if (!it) return;
    obs_data_t* d = obs_data_create();
    obs_data_set_int(d, "index", playlist_.currentIndex());
    obs_data_set_string(d, "title", it->title.c_str());
    obs_data_set_string(d, "path", it->path.c_str());
    obs_data_set_int(d, "durationMs", it->durationMs);
    pld::emitVendorEvent("item-started", d);
    obs_data_release(d);
}

void PlaylistDock::emitPlaylistChanged(const char* reason) {
    const QByteArray change(reason);
    if (!externalAutosavePath_.isEmpty() && change != "loaded" &&
        change != "switched" && change != "playlist-renamed") {
        externalAutosaveDirty_ = true;
        saveLibrarySoon();
    }
    obs_data_t* d = obs_data_create();
    obs_data_set_string(d, "reason", reason);
    obs_data_set_string(d, "playlistName", library_.active().name.c_str());
    obs_data_set_int(d, "count", playlist_.size());
    pld::emitVendorEvent("playlist-changed", d);
    obs_data_release(d);
}

void PlaylistDock::onNext() { recordPlayback(); applyPlayback(engine_.next()); }

void PlaylistDock::onPrev() { recordPlayback(); applyPlayback(engine_.prev()); }

void PlaylistDock::recordPlayback(bool force) {
    if (obsShutdown_ || !controller_.isBound() || (!controller_.isPlaying() && !controller_.isPaused())) return;
    const auto* item = playlist_.current();
    if (!item) return;
    const QString path = QString::fromStdString(controller_.currentFile());
    if (path.isEmpty() || path.size() > 8192 || QDir::cleanPath(path).compare(QDir::cleanPath(QString::fromStdString(item->path)), Qt::CaseInsensitive) != 0) return;
    const qint64 duration = controller_.currentDurationMs();
    const qint64 position = controller_.currentTimeMs();
    const bool paused = controller_.isPaused();
    if (duration <= 0 || position < 0 || position > duration) return;
    if (!force && path == recordedPath_ && position == recordedPosition_ && paused == recordedPaused_) return;
    QJsonObject record;
    record["path"] = path;
    record["file"] = QFileInfo(path).fileName();
    record["positionMs"] = position;
    record["durationMs"] = duration;
    record["recordedAt"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    if (store_.savePlaybackRecord(record)) {
        recordedPath_ = path;
        recordedPosition_ = position;
        recordedPaused_ = paused;
    }
}
void PlaylistDock::onTick() {
    if (obsShutdown_ || !seek_) return;
    controller_.reconcilePausedSeekMode();
    if (seekPreview_) {
        seekPreview_->validateTarget();
        if (!obsShutdown_ && settings_.chapterAutoSkip && controller_.isPlaying() && !seek_->isSliderDown() && playlist_.currentIndex() >= 0) {
            const qint64 target = seekPreview_->takeAutoSkip(controller_.currentTimeMs(), true);
            if (target >= 0) {
                blog(LOG_INFO, "[obs-playlist-deck] chapter skip to %lld ms", static_cast<long long>(target));
                if (controller_.seekMs(target)) static_cast<SeekSlider*>(seek_)->expectPosition(target);
            }
        }
    }
    if (!isVisible()) {
        if (floatingDeckMinimized()) checkSchedule();
        return;
    }
    refreshStreamStatus(true);
    checkSchedule();
    if (library_.active().scheduledStartMs < 0) updateNowPlayingTitle();
    const long long dur = controller_.currentDurationMs();
    const long long cur = controller_.currentTimeMs();
    // Only show progress for a clip this session has actually selected. Without
    // this, on startup the bound media source still holds the file from the
    // previous session and the counter would show that stale clip even though
    // no playlist item is loaded.
    if (playlist_.currentIndex() < 0) {
        static_cast<SeekSlider*>(seek_)->clearPending();
        if (!seek_->isSliderDown()) seek_->setValue(0);
        timeLabel_->clear();
    } else {
        if (dur > 0 && cur >= 0) {
            const long long shown = seek_->isSliderDown() ? dur * seek_->sliderPosition() / 1000
                : static_cast<SeekSlider*>(seek_)->displayPosition(cur);
            if (!seek_->isSliderDown()) seek_->setValue(static_cast<int>(1000.0 * shown / dur));
            const QString text = seekTimeText(shown, dur);
            // setText on an unchanged string still invalidates and repaints.
            if (timeLabel_->text() != text) timeLabel_->setText(text);
        } else {
            if (!seek_->isSliderDown()) seek_->setValue(0);
            timeLabel_->clear();
        }
    }
    // The countdown to a scheduled start lives in the same line as "up next".
    if (library_.active().scheduledStartMs >= 0) updateNowPlaying();
    const bool paused = controller_.isPaused();
    const bool playing = controller_.isPlaying();
    if (playPauseBtn_) setTransportIconState(controller_.isBound() && paused);
    if (muteBtn_) updateMuteButton();
    else updateVolume();
    snapshotPlayback(cur, dur, playing, paused);

    // Remote clients follow playback through this event instead of polling.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - lastStateEventMs_ >= kStateEventMs) {
        lastStateEventMs_ = now;
        obs_data_t* d = obs_data_create();
        obs_data_set_bool(d, "playing", playing);
        obs_data_set_int(d, "positionMs", cur);
        obs_data_set_int(d, "durationMs", dur);
        obs_data_set_int(d, "index", playlist_.currentIndex());
        pld::emitVendorEvent("playback-state", d);
        obs_data_release(d);
    }
}

void PlaylistDock::onSourceChanged(int) {
    if (seekPreview_) { seekPreview_->cancel(); seekPreview_->clearChapters(); }
    if (seek_) static_cast<SeekSlider*>(seek_)->clearPending();
    // The name lives in the item data, not the text: index 0 is the "no source
    // configured" placeholder, whose data is deliberately empty.
    const QString name = sourceCombo_->currentData().toString();
    if (name.isEmpty()) {
        recordPlayback();
        engine_.cancelStage();
        engine_.cancelQueuedNext();
        stagePauseWanted_ = false;
        sceneResume_.reset();
        controller_.unbind();
        if (!refreshing_) {
            settings_.source.clear();
            saveSettings();
        }
        setStatus(T("Status.NoSourceConfigured"), StatusKind::Warning);
        updateMuteButton();
        snapshotStatus();
        return;
    }
    if (!controller_.isBound() || controller_.boundName() != name.toStdString()) {
        recordPlayback();
        engine_.cancelStage();
        engine_.cancelQueuedNext();
        stagePauseWanted_ = false;
        sceneResume_.reset();
        controller_.bind(name.toStdString());
        observeSceneResume();
    }
    setStatus(T("Status.BoundTo").arg(name), StatusKind::Info);
    updateMuteButton();
    // Only a deliberate pick updates the remembered source. A programmatic
    // refresh must never overwrite it, or a scene collection that happens to
    // lack the chosen source would erase the user's configuration.
    if (!refreshing_) {
        settings_.source = name;
        saveSettings();
    }
    snapshotStatus();
}

void PlaylistDock::refreshSources() {
    // Track what the user asked for, not what the combo currently shows.
    QString wanted = sourceCombo_->currentData().toString();
    if (wanted.isEmpty()) wanted = settings_.source;

    refreshing_ = true;
    sourceCombo_->blockSignals(true);
    sourceCombo_->clear();
    // Index 0 is always the explicit "nothing configured" entry. Without it,
    // QComboBox auto-selects the first real source as soon as one is added, so
    // switching to a scene collection that lacks the configured source would
    // silently bind an arbitrary media source and then write over its file.
    sourceCombo_->addItem(T("NoSourceConfigured"), QString());
    for (const auto& n : MediaSourceController::listMediaSources()) {
        const QString name = QString::fromStdString(n);
        sourceCombo_->addItem(name, name);
    }
    const int idx = wanted.isEmpty() ? 0 : sourceCombo_->findData(wanted);
    int popupWidth = 0;
    for (int i = 0; i < sourceCombo_->count(); ++i)
        popupWidth = std::max(popupWidth, sourceCombo_->fontMetrics().horizontalAdvance(sourceCombo_->itemText(i)));
    sourceCombo_->view()->setMinimumWidth(popupWidth + 48);
    sourceCombo_->setCurrentIndex(idx >= 0 ? idx : 0);
    sourceCombo_->blockSignals(false);
    onSourceChanged(sourceCombo_->currentIndex());
    refreshing_ = false;
}

// ---- Saved-playlist file handling ----------------------------------------

bool PlaylistDock::loadPlaylistFile(const QString& path) {
    const QFileInfo info(path);
    // A playlist is text with one line per clip; anything this big is not one,
    // and reading it whole would freeze OBS. The remote Load request can name
    // any path on disk, so the ceiling belongs here rather than at the caller.
    if (info.size() > kMaxPlaylistBytes) {
        setStatus(T("Status.TooLarge").arg(kMaxPlaylistBytes / (1024 * 1024)), StatusKind::Error);
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        setStatus(T("Status.CannotOpen"), StatusKind::Error);
        return false;
    }
    const std::string text = f.readAll().toStdString();
    f.close();
    // Relative paths in a playlist are relative to the playlist's own folder.
    const std::string baseDir = info.absolutePath().toStdString();

    std::vector<PlaylistItem> items;
    size_t skipped = 0;
    if (path.endsWith(".json", Qt::CaseInsensitive)) {
        std::string n;
        const auto res = io::fromJson(text, n, items, baseDir);
        if (!res.ok) {
            setStatus(T("Status.InvalidPlaylist"), StatusKind::Error);
            return false;
        }
        skipped = res.skipped;
    } else {
        items = io::parseM3u(text, baseDir);
    }

    flushExternalAutosave();
    stopExternalAutosave();
    recordPlayback();
    recordUndo(T("Edit.Open"));
    QStringList toScan;
    for (const auto& it : items) toScan << QString::fromStdString(it.path);
    engine_.cancelStage();
    engine_.cancelQueuedNext();
    stagePauseWanted_ = false;
    playlist_.setItems(std::move(items));
    engine_.playlistChanged();
    existsCache_.clear();
    rebuildList();
    updateNowPlaying();
    emitPlaylistChanged("loaded");
    startScan(toScan, /*replacesPlaylist=*/true);
    if (skipped > 0)
        setStatus(T("Status.SkippedItems").arg(static_cast<int>(skipped)), StatusKind::Warning);
    return true;
}

void PlaylistDock::setLoadedPlaylist(const QString& path) {
    if (!externalAutosavePath_.isEmpty() &&
        QFileInfo(path).canonicalFilePath() != externalAutosavePath_)
        stopExternalAutosave();
    library_.mutableActive().sourcePath = path.toStdString();
    if (!loadedLabel_) return;
    if (path.isEmpty()) {
        loadedLabel_->setText(T("NoPlaylist"));
        loadedLabel_->setToolTip("");
        return;
    }
    loadedLabel_->setText(T("Loaded").arg(QFileInfo(path).fileName()));
    loadedLabel_->setToolTip(path);
    saveLibrarySoon();
}

void PlaylistDock::onSavePlaylist() {
    QString selectedFilter;
    QString path = QFileDialog::getSaveFileName(this, T("Dlg.SavePlaylist"), settings_.lastDir,
                                                "JSON (*.json);;M3U (*.m3u)", &selectedFilter);
    if (path.isEmpty()) return;
    // Honor the chosen filter for the format (the dialog doesn't always append
    // the extension), so picking "M3U" actually writes .m3u — not .json.
    const bool m3u = path.endsWith(".m3u", Qt::CaseInsensitive) ||
                     (!path.endsWith(".json", Qt::CaseInsensitive) &&
                      selectedFilter.contains("m3u", Qt::CaseInsensitive));
    if (!path.endsWith(".json", Qt::CaseInsensitive) && !path.endsWith(".m3u", Qt::CaseInsensitive))
        path += m3u ? ".m3u" : ".json";

    settings_.lastDir = QFileInfo(path).absolutePath();
    if (!writePlaylistTo(path)) {
        setStatus(T("Status.CannotWrite"), StatusKind::Error);
        return;
    }
    setLoadedPlaylist(path);
    saveSettings();
    setStatus(T("Status.Saved").arg(QFileInfo(path).fileName()), StatusKind::Success);
}

// Opt-in external autosave for the current file and session only.
static QByteArray externalPlaylistDigest(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxPlaylistBytes) return {};
    const QByteArray bytes = file.read(kMaxPlaylistBytes + 1);
    if (file.error() != QFileDevice::NoError || !file.atEnd() ||
        bytes.size() > kMaxPlaylistBytes) return {};
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

void PlaylistDock::stopExternalAutosave() {
    externalAutosaveDirty_ = false;
    externalAutosavePath_.clear();
    externalAutosaveDigest_.clear();
    externalAutosaveLock_.reset();
}

void PlaylistDock::setExternalAutosave(bool enabled) {
    if (!enabled) {
        flushExternalAutosave();
        stopExternalAutosave();
        return;
    }
    if (obsShutdown_ || !externalAutosavePath_.isEmpty()) return;
    const QString path = QFileInfo(QString::fromStdString(library_.active().sourcePath)).canonicalFilePath();
    if (path.isEmpty() || !(path.endsWith(".json", Qt::CaseInsensitive) ||
                           path.endsWith(".m3u", Qt::CaseInsensitive) ||
                           path.endsWith(".m3u8", Qt::CaseInsensitive))) {
        setStatus(T("Status.AutoSaveNeedsFile"), StatusKind::Warning);
        return;
    }
    if (path == QFileInfo(store_.libraryPath()).canonicalFilePath() ||
        path == QFileInfo(store_.settingsPath()).canonicalFilePath()) {
        setStatus(T("Status.AutoSaveConflict"), StatusKind::Warning);
        return;
    }
    auto lock = std::make_unique<QLockFile>(path + QStringLiteral(".pld-autosave.lock"));
    lock->setStaleLockTime(0);
    if (!lock->tryLock(0)) {
        setStatus(T("Status.AutoSaveConflict"), StatusKind::Warning);
        return;
    }
    const auto digest = externalPlaylistDigest(path);
    if (digest.isEmpty()) {
        setStatus(T("Status.CannotOpen"), StatusKind::Error);
        return;
    }
    externalAutosavePath_ = path;
    externalAutosaveDigest_ = digest;
    externalAutosaveLock_ = std::move(lock);
    externalAutosaveDirty_ = false;
}

QByteArray PlaylistDock::playlistFileBytes(const QString& path) const {
    const QFileInfo info(path);
    const std::string baseDir = info.absolutePath().toStdString();
    const bool m3u =
        path.endsWith(".m3u", Qt::CaseInsensitive) || path.endsWith(".m3u8", Qt::CaseInsensitive);
    const std::string text =
        m3u ? io::toM3u(playlist_.items(), baseDir, settings_.relativePaths)
            : io::toJson(info.completeBaseName().toStdString(), playlist_.items(), baseDir,
                         settings_.relativePaths);
    return QByteArray::fromStdString(text);
}

void PlaylistDock::flushExternalAutosave() {
    if (!externalAutosaveDirty_ || externalAutosavePath_.isEmpty()) return;
    const QString path = externalAutosavePath_;
    if (!externalAutosaveLock_ || !externalAutosaveLock_->isLocked() ||
        QFileInfo(QString::fromStdString(library_.active().sourcePath)).canonicalFilePath() != path ||
        externalPlaylistDigest(path) != externalAutosaveDigest_) {
        stopExternalAutosave();
        setStatus(T("Status.AutoSaveConflict"), StatusKind::Warning);
        return;
    }
    const QByteArray bytes = playlistFileBytes(path);
    if (bytes.size() > kMaxPlaylistBytes) {
        stopExternalAutosave();
        setStatus(T("Status.TooLarge").arg(kMaxPlaylistBytes / (1024 * 1024)), StatusKind::Error);
        return;
    }
    const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    if (digest != externalAutosaveDigest_ && !SettingsStore::writeAtomically(path, bytes)) {
        stopExternalAutosave();
        setStatus(T("Status.CannotWrite"), StatusKind::Error);
        return;
    }
    externalAutosaveDigest_ = digest;
    externalAutosaveDirty_ = false;
}

bool PlaylistDock::writePlaylistTo(const QString& path) {
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    const bool ownLock = !canonical.isEmpty() && canonical == externalAutosavePath_ &&
                         externalAutosaveLock_ && externalAutosaveLock_->isLocked();
    const QString target = canonical.isEmpty() ? info.absoluteFilePath() : canonical;
    QLockFile lock(target + QStringLiteral(".pld-autosave.lock"));
    lock.setStaleLockTime(0);
    if (!ownLock && !lock.tryLock(0)) return false;
    const QByteArray bytes = playlistFileBytes(path);
    if (!SettingsStore::writeAtomically(path, bytes)) return false;
    if (ownLock) {
        externalAutosaveDigest_ = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
        externalAutosaveDirty_ = false;
    }
    return true;
}

void PlaylistDock::onOpenPlaylist() {
    const QString path = QFileDialog::getOpenFileName(
        this, T("Dlg.OpenPlaylist"), settings_.lastDir,
        T("Dlg.PlaylistFilter") + QStringLiteral(" (*.json *.m3u *.m3u8)"));
    if (path.isEmpty()) return;
    settings_.lastDir = QFileInfo(path).absolutePath();
    saveSettings();
    if (loadPlaylistFile(path)) {
        setLoadedPlaylist(path);
        setStatus(T("Status.Opened").arg(QFileInfo(path).fileName()), StatusKind::Success);
    }
}

void PlaylistDock::onExportCsv() {
    if (playlist_.empty()) return;
    QString path =
        QFileDialog::getSaveFileName(this, T("Dlg.ExportCsv"), settings_.lastDir, "CSV (*.csv)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".csv", Qt::CaseInsensitive)) path += ".csv";
    if (!SettingsStore::writeAtomically(path,
                                        QByteArray::fromStdString(io::toCsv(playlist_.items())))) {
        setStatus(T("Status.CannotWrite"), StatusKind::Error);
        return;
    }
    settings_.lastDir = QFileInfo(path).absolutePath();
    saveSettings();
    setStatus(T("Status.Exported").arg(QFileInfo(path).fileName()), StatusKind::Success);
}

// NF-13. Other sources hold playlists too — a VLC source, OBS's own playlist
// source, whatever a plugin adds. Reading one is generic: find the array of
// paths in its settings. Driving one is not, so the deck imports rather than
// writing settings it has never seen — which is exactly the mistake that left
// VLC support broken for three releases.
void PlaylistDock::onImportFromSource() {
    const auto sources = MediaSourceController::listPlaylistCapableSources();
    if (sources.empty()) {
        setStatus(T("Status.NoImportSource"), StatusKind::Warning);
        return;
    }
    QStringList names;
    for (const auto& n : sources) names << QString::fromStdString(n);
    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, T("Dlg.ImportFromSource"),
                                                 T("Dlg.ImportSourceLabel"), names, 0, false, &ok);
    if (!ok || chosen.isEmpty()) return;

    const auto paths = MediaSourceController::readSourcePlaylist(chosen.toStdString());
    QStringList media;
    for (const auto& p : paths) media << QString::fromStdString(p);
    if (media.isEmpty()) {
        setStatus(T("Status.ImportEmpty").arg(chosen), StatusKind::Warning);
        return;
    }
    addPaths(media);
}

void PlaylistDock::setStatus(const QString& msg, StatusKind kind) {
    if (!status_) return;
    // Keep the compact toolbar quiet during ordinary operations.
    // A normal result replaces any previous status, but draws no text.
    if (kind == StatusKind::Info || kind == StatusKind::Success) {
        if (statusTimer_) statusTimer_->stop();
        status_->clear();
        status_->hide();
        return;
    }
    QColor color;
    switch (kind) {
    case StatusKind::Error:
        color = pld::style::error(palette());
        break;
    case StatusKind::Warning:
        color = pld::style::warning(palette());
        break;
    case StatusKind::Success:
        color = pld::style::success(palette());
        break;
    case StatusKind::Info:
        color = pld::style::textSecondary(palette());
        break;
    }
    status_->setStyleSheet(QStringLiteral("color:%1;").arg(color.name()));
    status_->setText(msg);
    status_->setVisible(!msg.isEmpty());

    // Transient feedback clears itself; things that went wrong stay up until
    // something else happens, because they are what the operator needs to read.
    if (statusTimer_) {
        statusTimer_->stop();
        if (kind == StatusKind::Info || kind == StatusKind::Success)
            statusTimer_->start(kStatusFadeMs);
    }
}

// ---- Settings persistence ------------------------------------------------

void PlaylistDock::saveSettings() const {
    DeckSettings out = settings_;
    // The engine owns the mode; the struct only carries it to disk.
    out.mode = engine_.mode();
    if (!store_.saveSettings(out))
        blog(LOG_ERROR, "[obs-playlist-deck] settings save failed");
}

void PlaylistDock::loadSettings() {
    settings_ = store_.loadSettings();
    engine_.setMarkPlayed(settings_.workMarkPlayed);
    engine_.setMode(settings_.mode);
    engine_.setWorkShuffle(settings_.workShuffle);

}

void PlaylistDock::applyLocale() {
    if (settings_.language != "auto" && !settings_.language.isEmpty())
        obs_module_set_locale(settings_.language.toUtf8().constData());
    if (floatingTitleBar_) {
        for (const auto& caption : {std::make_pair("pldTitleClose", "Window.Close"),
                                   std::make_pair("pldTitleMinimize", "Window.Minimize")}) {
            if (auto* button = floatingTitleBar_->findChild<QPushButton*>(QString::fromLatin1(caption.first))) {
                button->setAccessibleName(T(caption.second));
                button->setToolTip(T(caption.second));
            }
        }
    }
}

void PlaylistDock::applyLocaleAndRebuild() {
    applyLocale();
    streamStatus_ = -1;
    refreshStreamStatus();
    const QString loaded = QString::fromStdString(library_.active().sourcePath);
    buildUi(); // recreates all widgets with the new language
    // OBS owns the QDockWidget this widget lives in; retitle it through the parent.
    if (auto* dock = qobject_cast<QDockWidget*>(parentWidget()))
        dock->setWindowTitle(dockTitle());
    refreshSources();
    rebuildList();
    setLoadedPlaylist(loaded);
}

void PlaylistDock::onOpenSettings() {
    if (seekPreview_) seekPreview_->cancel();
    recordPlayback();
    SettingsDialog dlg(settings_, this, store_.loadPlaybackRecord());
    const auto applyFont = [this](const QString& family, int size) {
        if (!list_) return;
        QFont f(family, size);
        f.setWeight(QFont::Normal);
        f.setLetterSpacing(QFont::PercentageSpacing, 100);
        static_cast<ItemDelegate*>(list_->itemDelegate())->setPlaylistFont(f);
        list_->setFont(f);
        if (filterEdit_) {
            filterEdit_->setFont(f);
            filterEdit_->setFixedHeight(qMax(kButtonPx, filterEdit_->fontMetrics().height() + 8));
        }
        list_->doItemsLayout();
        list_->viewport()->update();
    };
    connect(&dlg, &SettingsDialog::playlistFontPreview, this, applyFont);

    connect(&dlg, &SettingsDialog::restoreBackupRequested, this, [this, &dlg]() {
        const QStringList list = store_.backups();
        if (list.isEmpty()) {
            setStatus(T("Status.NoBackups"), StatusKind::Info);
            return;
        }
        QStringList labels;
        for (const QString& path : list)
            labels << QFileInfo(path).completeBaseName().mid(
                static_cast<int>(QStringLiteral("library-").size()));
        bool ok = false;
        const QString chosen = QInputDialog::getItem(
            &dlg, T("Dlg.RestoreBackup"), T("Dlg.RestoreBackupLabel"), labels, 0, false, &ok);
        if (!ok) return;
        const int index = labels.indexOf(chosen);
        if (index < 0) return;
        LibraryData data = store_.readBackup(list.at(index));
        if (!data.ok) {
            setStatus(T("Status.BackupUnreadable"), StatusKind::Error);
            return;
        }
        // The library as it stands is backed up first: restoring an old copy
        // must not be the thing that loses today's work.
        saveLibraryNow();
        store_.backupLibrary(/*force=*/true);
        library_.setEntries(std::move(data.entries), data.active);
        updatePlaylistCombo();
        activateLibraryEntry(library_.activeIndex());
        saveLibraryNow();
        setStatus(T("Status.BackupRestored"), StatusKind::Success);
    });

    // The automatic check runs once at OBS startup; this is the way to ask again
    // without restarting, and it reports the outcome in the status line.
    connect(&dlg, &SettingsDialog::checkUpdatesRequested, this, [this]() {
        if (!updateChecker_) return;
        if (updateChecker_->check(true)) setStatus(T("Status.UpdateChecking"), StatusKind::Info);
    });

    if (dlg.exec() != QDialog::Accepted) {
        if (settings_.settingsTab != dlg.selectedTab()) {
            settings_.settingsTab = dlg.selectedTab();
            saveSettings();
        }
        applyFont(settings_.playlistFont, settings_.playlistFontSize);
        return;
    }
    const DeckSettings edited = dlg.result();
    const bool langChanged = (edited.language != settings_.language);
    const bool sceneResumeChanged = (edited.sceneResume != settings_.sceneResume);
    const bool statusPositionChanged = (edited.streamStatusByProfile != settings_.streamStatusByProfile);
    settings_ = edited;
    if (statusPositionChanged) applyStreamStatusPlacement();
    if (sceneResumeChanged) { sceneResume_.reset(); observeSceneResume(); }
    if (seekPreview_) {
        seekPreview_->configure(settings_.seekPreviewEnabled, settings_.seekPreviewWidth, settings_.seekPreviewDelayMs);
        seekPreview_->configureChapters(settings_.chapterMarkersEnabled);
        seekPreview_->setChapterSkipWords(settings_.chapterSkipWords, settings_.chapterPartialMatch);
        seekPreview_->setChapterKeepRules(settings_.chapterKeepRules);
        seekPreview_->configureAutoSkip(settings_.chapterAutoSkip);
    }
    saveSettings();
    if (langChanged) applyLocaleAndRebuild();
    else applyFont(settings_.playlistFont, settings_.playlistFontSize);
    setStatus(T("Settings.Saved"), StatusKind::Success);
}

void PlaylistDock::onUpdateResult(const QString& body, const QString& error, bool manual) {
    if (obsShutdown_) return;
    if (!error.isEmpty()) {
        blog(LOG_WARNING, "[obs-playlist-deck] update check failed: %s", qPrintable(error));
        if (manual) setStatus(T("Status.UpdateCheckFailed").arg(error), StatusKind::Error);
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(body.toUtf8());
    if (!doc.isObject()) {
        blog(LOG_WARNING, "[obs-playlist-deck] update check: unexpected response");
        if (manual) setStatus(T("Status.UpdateCheckFailed").arg("bad response"), StatusKind::Error);
        return;
    }
    const QString tag = doc.object().value("tag_name").toString();
    if (tag.isEmpty()) {
        if (manual) setStatus(T("Status.UpdateCheckFailed").arg("no tag_name"), StatusKind::Error);
        return;
    }
    if (pld::isNewerVersion(tag.toStdString(), PLD_VERSION)) {
        // Non-ASCII inside a QStringLiteral must be written as a universal
        // character name. QStringLiteral expands to a UTF-16 u"" literal, where
        // "\xE2\x86\x97" is three code units (U+00E2 U+0086 U+0097 - an accented
        // "a" plus two invisible controls), not the three UTF-8 bytes of one
        // arrow. "↗" is transcoded by the compiler and is correct on every
        // platform and toolchain.
        updateText_ = QStringLiteral("%1 \u2197").arg(T("Link.UpdateTo").arg(tag));
        updateLink_->setText(updateText_);
        updateLink_->setVisible(true);
        setStatus(T("Status.UpdateAvailable").arg(tag), StatusKind::Info);
    } else if (manual) {
        setStatus(T("Status.UpToDate").arg(PLD_VERSION), StatusKind::Success);
    }
}

// ---- Hotkeys -------------------------------------------------------------

namespace {
void hotkeyCallback(void* data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
    if (!pressed) return;
    auto* t = static_cast<PlaylistDock::HotkeyTarget*>(data);
    if (!t || !t->dock) return;
    PlaylistDock* dock = t->dock;
    if (t->index >= 0) {
        const int index = t->index;
        QMetaObject::invokeMethod(
            dock, [dock, index]() { dock->wsPlayIndex(index); }, Qt::QueuedConnection);
        return;
    }
    auto method = t->method;
    if (!method) return;
    QMetaObject::invokeMethod(
        dock, [dock, method]() { (dock->*method)(); }, Qt::QueuedConnection);
}
} // namespace

void PlaylistDock::registerHotkeys() {
    auto reg = [this](const char* id, const char* desc, void (PlaylistDock::*fn)(), int index) {
        // The target used to be a bare `new` that nothing freed. It is owned
        // here and released only after every hotkey is unregistered.
        auto target = std::make_unique<HotkeyTarget>();
        target->dock = this;
        target->method = fn;
        target->index = index;
        const obs_hotkey_id id_ =
            obs_hotkey_register_frontend(id, desc, hotkeyCallback, target.get());
        hotkeyTargets_.push_back(std::move(target));
        hotkeys_.push_back(id_);
    };
    reg("obs-playlist-deck.next", "Playlist Deck: Next", &PlaylistDock::onNext, -1);
    reg("obs-playlist-deck.prev", "Playlist Deck: Previous", &PlaylistDock::onPrev, -1);
    reg("obs-playlist-deck.playpause", "Playlist Deck: Play/Pause",
        &PlaylistDock::onTogglePlayPause, -1);
    reg("obs-playlist-deck.stop", "Playlist Deck: Stop", &PlaylistDock::onStop, -1);
    reg("obs-playlist-deck.panic", "Playlist Deck: Panic (stop and cut away)",
        &PlaylistDock::onPanic, -1);
    reg("obs-playlist-deck.recheck", "Playlist Deck: Recheck missing files",
        &PlaylistDock::onRecheckFiles, -1);
    reg("obs-playlist-deck.mute", "Playlist Deck: Mute/unmute the bound source",
        &PlaylistDock::onToggleMute, -1);
    // Direct item triggers, for MIDI controllers and foot pedals mapped through
    // OBS's own hotkey system.
    for (int i = 1; i <= 9; ++i) {
        const std::string id = "obs-playlist-deck.play" + std::to_string(i);
        const std::string desc = "Playlist Deck: Play item " + std::to_string(i);
        reg(id.c_str(), desc.c_str(), nullptr, i - 1);
    }
}

void PlaylistDock::unregisterHotkeys() {
    for (auto id : hotkeys_)
        if (id != OBS_INVALID_HOTKEY_ID) obs_hotkey_unregister(id);
    hotkeys_.clear();
    // Only now can the targets go: no callback can still reach them.
    hotkeyTargets_.clear();
}
