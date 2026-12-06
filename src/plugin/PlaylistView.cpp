// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-05: explicit insertion feedback; R2 uses vertical geometry and a transparent drag image.
#include "PlaylistView.hpp"
#include "DeckStyle.hpp"

#include <QAbstractItemModel>
#include <QColor>
#include <QDrag>
#include <QPixmap>
#include <QCursor>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QScrollBar>
#include <QApplication>
#include <QStyle>
#include <QHelpEvent>
#include <QToolTip>
#include <QItemSelectionModel>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainter>
#include <QPen>
#include <QUrl>

PlaylistView::PlaylistView(QWidget* parent) : QListView(parent) {
    setObjectName("pldList");
    // Multi-selection: removing or reordering a block of clips is the common
    // edit before a show, and doing it one row at a time was busywork.
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setDragDropMode(QAbstractItemView::InternalMove); // reorder by drag
    setDragDropOverwriteMode(false);
    setDefaultDropAction(Qt::MoveAction);
    setAcceptDrops(true);
    setDropIndicatorShown(false); // custom line shares the actual drop destination
    setAutoScroll(true);
    setAutoScrollMargin(24);
    setEditTriggers(QAbstractItemView::NoEditTriggers); // renaming is explicit
    setContextMenuPolicy(Qt::CustomContextMenu);
    setUniformItemSizes(false);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setCursor(Qt::ArrowCursor);
    viewport()->setCursor(Qt::ArrowCursor);
    setMouseTracking(true);
    dragScrollTimer_.setInterval(40);
    connect(&dragScrollTimer_, &QTimer::timeout, this, [this]() {
        if (!ownDrag_ || !internalDropActive_) return;
        const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        const QRect r = viewport()->rect();
        if (!r.contains(pos)) return;
        const int edge = qMin(64, r.height()/3);
        if (edge <= 0) return;
        const int top = pos.y() - r.top(), bottom = r.bottom() - pos.y();
        const int delta = top < edge ? -(8 + 56*(edge-top)/edge) : bottom < edge ? 8 + 56*(edge-bottom)/edge : 0;
        if (delta) verticalScrollBar()->setValue(verticalScrollBar()->value()+delta);
        internalDropPos_ = pos;
        viewport()->update();
    });
    selectedHoverTimer_.setSingleShot(true);
    connect(&selectedHoverTimer_, &QTimer::timeout, this, [this]() {
        const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        const QModelIndex idx = indexAt(pos);
        if (!isVisible() || !viewport()->rect().contains(pos) || QApplication::mouseButtons() != Qt::NoButton || !idx.isValid() || idx != QModelIndex(selectedHoverIndex_) || !selectionModel() || !selectionModel()->isSelected(idx)) return;
        const QString tip = idx.data(Qt::ToolTipRole).toString();
        if (!tip.isEmpty()) QToolTip::showText(QCursor::pos(), tip.toHtmlEscaped(), viewport(), visualRect(idx));
    });
}

void PlaylistView::mouseReleaseEvent(QMouseEvent* event) {
    QListView::mouseReleaseEvent(event);
    selectedHoverTimer_.stop();
    const auto idx = indexAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && idx.isValid() && selectionModel() && selectionModel()->isSelected(idx)) {
        selectedHoverIndex_ = idx;
        selectedHoverTimer_.start(qMax(200, style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, this)));
    }
}
void PlaylistView::mouseMoveEvent(QMouseEvent* event) {
    selectedHoverTimer_.stop();
    viewport()->setCursor(Qt::ArrowCursor);
    QListView::mouseMoveEvent(event);
}
bool PlaylistView::viewportEvent(QEvent* event) {
    if (event->type() == QEvent::Leave || event->type() == QEvent::Hide || event->type() == QEvent::MouseButtonPress) selectedHoverTimer_.stop();
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const auto idx = indexAt(help->pos());
        if (!idx.isValid() || !selectionModel() || !selectionModel()->isSelected(idx)) {
            QToolTip::hideText(); event->accept(); return true;
        }
    }
    return QListView::viewportEvent(event);
}

void PlaylistView::setPlaceholder(const QString& title, const QString& hint) {
    placeholderTitle_ = title;
    placeholderHint_ = hint;
    viewport()->update();
}

// A row boundary in the pre-move model. The same calculation drives the
// marker and the actual drop, including after native edge autoscrolling.
int PlaylistView::internalDropRow(const QPoint& pos, int* lineY) const {
    if (!model() || !viewport()->rect().contains(pos)) return -1;
    const int count = model()->rowCount();
    if (count == 0) { if (lineY) *lineY = 3; return 0; }
    // Use vertical row geometry, not indexAt's item hit region: a cursor
    // over the blank width of a short title or between rows must not append.
    int last = -1;
    int lastBottom = -1;
    for (int i = 0; i < count; ++i) {
        if (isRowHidden(i)) continue;
        const QRect rect = visualRect(model()->index(i, 0));
        if (!rect.isValid()) continue;
        if (pos.y() < rect.top() + rect.height() / 2) {
            if (lineY) *lineY = rect.top();
            return i;
        }
        last = i;
        lastBottom = rect.bottom() + 1;
    }
    if (last < 0) { if (lineY) *lineY = 3; return count; }
    if (lineY) *lineY = lastBottom;
    return last + 1;
}

void PlaylistView::startDrag(Qt::DropActions supportedActions) {
    if (!model() || !(supportedActions & Qt::MoveAction)) return;
    QModelIndexList indexes;
    for (const QModelIndex& idx : selectedIndexes()) {
        if (idx.isValid() && !isRowHidden(idx.row()) &&
            (model()->flags(idx) & Qt::ItemIsDragEnabled))
            indexes.append(idx);
    }
    if (indexes.isEmpty()) return;
    QMimeData* mime = model()->mimeData(indexes);
    if (!mime) return;
    QDrag drag(this);
    drag.setMimeData(mime);
    // A valid transparent pixmap suppresses Qt's default row-name image.
    QPixmap transparent(1, 1);
    transparent.fill(Qt::transparent);
    drag.setPixmap(transparent);
    drag.setHotSpot(QPoint(0, 0));
    ownDrag_ = true;
    qApp->installEventFilter(this);
    setAutoScroll(false);
    dragScrollTimer_.start();
    drag.exec(Qt::MoveAction, Qt::MoveAction);
    dragScrollTimer_.stop();
    setAutoScroll(true);
    qApp->removeEventFilter(this);
    ownDrag_ = false;
    setState(NoState);
    // Also clear on Escape or an ignored drop outside this view.
    internalDropActive_ = false;
    stopAutoScroll();
    viewport()->update();
}

bool PlaylistView::eventFilter(QObject* watched, QEvent* event) {
    if (ownDrag_ && event->type() == QEvent::Wheel) {
        const auto* wheel = static_cast<QWheelEvent*>(event);
        const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        if (viewport()->rect().contains(pos)) {
            const int delta = wheel->pixelDelta().y() ? wheel->pixelDelta().y() : wheel->angleDelta().y();
            if (delta) verticalScrollBar()->setValue(verticalScrollBar()->value()-qBound(-480, delta, 480));
            internalDropPos_ = pos;
            viewport()->update();
            return true;
        }
    }
    return QListView::eventFilter(watched,event);
}

void PlaylistView::dragEnterEvent(QDragEnterEvent* e) {
    internalDropActive_ = false;
    if (e->mimeData()->hasUrls()) {
        dropActive_ = false;
        internalDropPos_ = e->position().toPoint();
        internalDropActive_ = internalDropRow(internalDropPos_) >= 0;
        viewport()->update();
        if (internalDropActive_ && (e->possibleActions() & Qt::CopyAction)) {
            e->setDropAction(Qt::CopyAction);
            e->accept();
        } else e->ignore();
    } else {
        QListView::dragEnterEvent(e); // internal move
    }
}

void PlaylistView::dragMoveEvent(QDragMoveEvent* e) {
    if (e->mimeData()->hasUrls()) {
        internalDropPos_ = e->position().toPoint();
        internalDropActive_ = internalDropRow(internalDropPos_) >= 0;
        viewport()->update();
        if (internalDropActive_ && (e->possibleActions() & Qt::CopyAction)) {
            e->setDropAction(Qt::CopyAction);
            e->accept();
        } else e->ignore();
        return;
    }
    QListView::dragMoveEvent(e); // keep native edge autoscroll
    internalDropActive_ = false;
    if (e->source() == this && (e->possibleActions() & Qt::MoveAction)) {
        internalDropPos_ = e->position().toPoint();
        const int row = internalDropRow(internalDropPos_);
        if (row >= 0 && model()->canDropMimeData(e->mimeData(), Qt::MoveAction,
                                               row, 0, QModelIndex())) {
            internalDropActive_ = true;
            e->setDropAction(Qt::MoveAction);
            e->accept();
        } else {
            e->ignore();
        }
    }
    viewport()->update();
}

void PlaylistView::dragLeaveEvent(QDragLeaveEvent* e) {
    internalDropActive_ = false;
    dropActive_ = false;
    viewport()->update();
    QListView::dragLeaveEvent(e);
}

void PlaylistView::dropEvent(QDropEvent* e) {
    internalDropActive_ = false;
    dropActive_ = false;
    viewport()->update();
    // External files are copied into the list at the same boundary as the marker.
    if (e->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl& u : e->mimeData()->urls()) {
            if (u.isLocalFile()) paths << u.toLocalFile();
        }
        const int row = internalDropRow(e->position().toPoint());
        if (!paths.isEmpty() && row >= 0 && (e->possibleActions() & Qt::CopyAction)) {
            e->setDropAction(Qt::CopyAction);
            e->accept();
            emit filesDropped(paths, row);
        } else e->ignore();
        return;
    }
    if (e->source() == this && (e->possibleActions() & Qt::MoveAction)) {
        const QPoint pos = e->position().toPoint();
        const int row = internalDropRow(pos);
        stopAutoScroll();
        setState(NoState);
        // The existing model emits moveRequested and deliberately returns
        // false. Ignore the Qt move so its source rows are never deleted a
        // second time after the dock has reordered the playlist.
        e->ignore();
        if (row >= 0 && model()->canDropMimeData(e->mimeData(), Qt::MoveAction,
                                               row, 0, QModelIndex()))
            model()->dropMimeData(e->mimeData(), Qt::MoveAction, row, 0, QModelIndex());
        return;
    }
    QListView::dropEvent(e);
}

void PlaylistView::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (currentIndex().isValid()) {
            emit playRequested();
            return;
        }
        break;
    case Qt::Key_Delete:
        if (currentIndex().isValid()) {
            emit removeRequested();
            return;
        }
        break;
    case Qt::Key_F2:
        if (currentIndex().isValid()) {
            emit renameRequested();
            return;
        }
        break;
    default:
        break;
    }
    QListView::keyPressEvent(e);
}

void PlaylistView::paintEvent(QPaintEvent* e) {
    QListView::paintEvent(e);
    const bool empty = (model() == nullptr || model()->rowCount() == 0);
    if (!empty && !dropActive_ && !internalDropActive_) return;

    QPainter p(viewport());
    const QRect r = viewport()->rect();

    if (internalDropActive_ && r.width() >= 16 && r.height() >= 8) {
        int y = 0;
        if (internalDropRow(internalDropPos_, &y) >= 0) {
            y = qBound(3, y, r.height() - 4);
            const QPoint left(5, y), right(r.width() - 6, y);
            QPen line(pld::style::accent(palette()));
            line.setWidth(1);
            line.setCapStyle(Qt::FlatCap);
            p.setPen(line);
            p.drawLine(left, right);
        }
    }


    if (!empty || placeholderTitle_.isEmpty()) return;

    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    p.setPen(pld::style::textSecondary(palette()));
    const QRect titleRect(r.left() + 12, r.top() + r.height() / 2 - 22, r.width() - 24, 20);
    p.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter, placeholderTitle_);

    f.setBold(false);
    p.setFont(f);
    const QRect hintRect(r.left() + 12, titleRect.bottom() + 2, r.width() - 24, 40);
    p.drawText(hintRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, placeholderHint_);
}
