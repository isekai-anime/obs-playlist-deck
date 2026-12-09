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
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainter>
#include <QPaintEvent>
#include <QSet>
#include <QVector>
#include <QAbstractItemDelegate>
#include <QStyleOptionViewItem>
#include <QPen>
#include <QUrl>
#include <memory>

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
        if (!ownDrag_) return;
        if (!(QApplication::mouseButtons() & Qt::LeftButton) || !isVisible()) { finishInternalDrag(false); return; }
        if (!internalDropActive_) return;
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
    toastTimer_.setSingleShot(true);
    connect(&toastTimer_, &QTimer::timeout, this, [this]() {
        toastMessage_.clear();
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
    if (ownDrag_ && event->button() == Qt::LeftButton) {
        finishInternalDrag(true, event->position().toPoint());
        event->accept(); return;
    }
    QListView::mouseReleaseEvent(event);
    selectedHoverTimer_.stop();
    const auto idx = indexAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && idx.isValid() && selectionModel() && selectionModel()->isSelected(idx)) {
        selectedHoverIndex_ = idx;
        selectedHoverTimer_.start(qMax(200, style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, this)));
    }
}
void PlaylistView::mouseMoveEvent(QMouseEvent* event) {
    if (ownDrag_) {
        if (!(event->buttons() & Qt::LeftButton)) finishInternalDrag(false);
        else {
            internalDropPos_ = event->position().toPoint();
            internalDropActive_ = viewport()->rect().contains(internalDropPos_);
            viewport()->update();
        }
        event->accept(); return;
    }
    selectedHoverTimer_.stop();
    viewport()->setCursor(Qt::ArrowCursor);
    QListView::mouseMoveEvent(event);
}
bool PlaylistView::viewportEvent(QEvent* event) {
    if (ownDrag_ && (event->type() == QEvent::Hide || event->type() == QEvent::UngrabMouse)) finishInternalDrag(false);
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

void PlaylistView::showToast(const QString& message) {
    toastMessage_ = message;
    toastTimer_.start(3000);
    viewport()->update();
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
    // Internal reorder stays inside this view. Avoid Windows OLE's modal
    // QDrag loop, which consumes wheel events before Qt can deliver them.
    if (!(QApplication::mouseButtons() & Qt::LeftButton) || ownDrag_) return;
    draggedIndexes_.clear();
    for (const auto& idx : indexes) draggedIndexes_.append(QPersistentModelIndex(idx));
    ownDrag_ = true;
    internalDropPos_ = viewport()->mapFromGlobal(QCursor::pos());
    internalDropActive_ = viewport()->rect().contains(internalDropPos_);
    qApp->installEventFilter(this);
    setAutoScroll(false);
    stopAutoScroll();
    viewport()->grabMouse(Qt::ArrowCursor);
    dragScrollTimer_.start();
    viewport()->update();
}

void PlaylistView::finishInternalDrag(bool commit, const QPoint& pos) {
    if (!ownDrag_) return;
    ownDrag_ = false;
    dragScrollTimer_.stop();
    qApp->removeEventFilter(this);
    if (QWidget::mouseGrabber() == viewport()) viewport()->releaseMouse();
    setAutoScroll(true);
    stopAutoScroll();
    setState(NoState);
    internalDropActive_ = false;
    viewport()->update();
    QModelIndexList indexes;
    for (const auto& idx : draggedIndexes_) {
        if (!idx.isValid() || idx.model() != model()) { commit = false; break; }
        indexes.append(QModelIndex(idx));
    }
    draggedIndexes_.clear();
    if (!commit || !model() || indexes.isEmpty()) return;
    const int row = internalDropRow(pos);
    if (row < 0) return;
    std::unique_ptr<QMimeData> mime(model()->mimeData(indexes));
    if (mime && model()->canDropMimeData(mime.get(), Qt::MoveAction, row, 0, QModelIndex()))
        model()->dropMimeData(mime.get(), Qt::MoveAction, row, 0, QModelIndex());
}

bool PlaylistView::eventFilter(QObject* watched, QEvent* event) {
    if (ownDrag_ && event->type() == QEvent::ApplicationDeactivate) finishInternalDrag(false);
    if (ownDrag_ && event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) { finishInternalDrag(false); return true; }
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
    // Paint the prospective order only while our internal drag is active.
    // Keep the real model, selection, playback and scroll geometry unchanged.
    bool preview = ownDrag_ && internalDropActive_ && model();
    if (preview) {
        const int destination = internalDropRow(internalDropPos_);
        const int count = model()->rowCount();
        // Bound the extra preview work; very large lists keep the existing marker.
        preview = destination >= 0 && count <= 20000;
        if (preview) {
            QVector<int> moved, rest, visibleRows;
            QSet<int> selected;
            for (const auto& idx : draggedIndexes_) {
                if (!idx.isValid() || idx.model() != model()) { preview = false; break; }
                selected.insert(idx.row());
            }
            if (preview) {
                int insertAt = 0;
                for (int i = 0; i < count; ++i) {
                    if (isRowHidden(i)) continue;
                    visibleRows.append(i);
                    if (selected.contains(i)) moved.append(i);
                    else {
                        if (i < destination) ++insertAt;
                        rest.append(i);
                    }
                }
                preview = !moved.isEmpty() && visibleRows.size() == moved.size() + rest.size();
                if (preview) {
                    QVector<int> order;
                    order.reserve(visibleRows.size());
                    for (int i = 0; i < insertAt; ++i) order.append(rest[i]);
                    for (int row : moved) order.append(row);
                    for (int i = insertAt; i < rest.size(); ++i) order.append(rest[i]);
                    QPainter painter(viewport());
                    painter.setClipRegion(e->region());
                    QStyleOptionViewItem opt;
                    initViewItemOption(&opt);
                    // The viewport's normal background is supplied by Qt or
                    // PlaylistAlphaRoot, including the existing transparency.
                    for (int i = 0; i < visibleRows.size(); ++i) {
                        const QRect rect = visualRect(model()->index(visibleRows[i], 0));
                        if (!rect.intersects(viewport()->rect()) || !e->region().intersects(rect)) continue;
                        const QModelIndex idx = model()->index(order[i], 0);
                        QStyleOptionViewItem item(opt);
                        item.rect = rect;
                        item.state.setFlag(QStyle::State_Selected, selected.contains(order[i]));
                        item.state.setFlag(QStyle::State_HasFocus, false);
                        itemDelegateForIndex(idx)->paint(&painter, item, idx);
                    }
                }
            }
        }
    }
    if (!preview) QListView::paintEvent(e);
    const bool empty = (model() == nullptr || model()->rowCount() == 0);
    if (!empty && !dropActive_ && !internalDropActive_ && toastMessage_.isEmpty()) return;

    QPainter p(viewport());
    const QRect r = viewport()->rect();

    if (!preview && internalDropActive_ && r.width() >= 16 && r.height() >= 8) {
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


    if (empty && !placeholderTitle_.isEmpty()) {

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

    // Paint directly over the viewport: no widget, layout change or mouse interception.
    if (!toastMessage_.isEmpty() && r.width() > 24 && r.height() > 32) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        QFont toastFont = font();
        if (toastFont.pixelSize() > 0)
            toastFont.setPixelSize(qMax(1, qRound(toastFont.pixelSize() * 1.2)));
        else if (toastFont.pointSizeF() > 0)
            toastFont.setPointSizeF(toastFont.pointSizeF() * 1.2);
        toastFont.setWeight(QFont::DemiBold);
        p.setFont(toastFont);
        const QFontMetrics fm(p.font());
        const int w = qMin(r.width() - 16, fm.horizontalAdvance(toastMessage_) + 24);
        const int h = qMin(r.height() - 16, fm.height() + 16);
        const QRect toast(r.center().x() - w / 2, r.bottom() - h - 7, w, h);
        p.setPen(QColor(100, 100, 100, 190));
        p.setBrush(QColor(12, 12, 12, 224));
        p.drawRoundedRect(toast, 5, 5);
        p.setPen(QColor("#569cff"));
        p.drawText(toast.adjusted(8, 0, -8, 0), Qt::AlignCenter,
                   fm.elidedText(toastMessage_, Qt::ElideRight, qMax(0, w - 16)));
        p.restore();
    }
}
