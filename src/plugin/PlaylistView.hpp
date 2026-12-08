// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Modified 2026-12-05: explicit insertion feedback for internal reorder.
#include <QListView>
#include <QTimer>
#include <QPersistentModelIndex>
#include <QPoint>
#include <QString>
#include <QStringList>

// The playlist list: a QListView over PlaylistModel.
//
// It keeps what the old QListWidget did — media files dropped from the file
// manager, reorder by drag, keyboard operation, and an empty state that says
// how to fill it — and adds nothing the model can do better.
class PlaylistView : public QListView {
    Q_OBJECT
public:
    explicit PlaylistView(QWidget* parent = nullptr);

    // Two lines drawn centred when the list is empty: what this is, and how to
    // fill it. Localized by the dock.
    void setPlaceholder(const QString& title, const QString& hint);
    void showToast(const QString& message);

signals:
    void filesDropped(const QStringList& paths, int destination);
    // Keyboard equivalents of the toolbar, so the dock is operable without a
    // mouse: Return plays, Delete removes, F2 renames.
    void playRequested();
    void removeRequested();
    void renameRequested();

protected:
    bool viewportEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dragMoveEvent(QDragMoveEvent* e) override;
    void dragLeaveEvent(QDragLeaveEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private:
    int internalDropRow(const QPoint& pos, int* lineY = nullptr) const;
    bool internalDropActive_ = false;
    QPoint internalDropPos_;
    QString placeholderTitle_;
    QString placeholderHint_;
    QString toastMessage_;
    QTimer toastTimer_;
    bool dropActive_ = false;
    void finishInternalDrag(bool commit, const QPoint& pos = {});
    QList<QPersistentModelIndex> draggedIndexes_;
    QTimer dragScrollTimer_;
    bool ownDrag_ = false;
    QTimer selectedHoverTimer_;
    QPersistentModelIndex selectedHoverIndex_;
};
