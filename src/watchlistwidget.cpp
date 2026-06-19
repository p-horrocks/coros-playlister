#include "watchlistwidget.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>

#include <algorithm>

namespace {

constexpr int PathRole = Qt::UserRole + 1;
constexpr int OriginRole = Qt::UserRole + 2;

bool isMp3(const QFileInfo &fileInfo)
{
    return fileInfo.isFile() && fileInfo.suffix().compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0;
}

} // namespace

WatchListWidget::WatchListWidget(QWidget *parent)
    : QListWidget(parent)
{
    setAcceptDrops(true);
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDragDropOverwriteMode(false);
    setDefaultDropAction(Qt::MoveAction);
    setDropIndicatorShown(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
}

bool WatchListWidget::hasFileName(const QString &fileName) const
{
    for (int row = 0; row < count(); ++row) {
        if (item(row)->text().compare(fileName, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

bool WatchListWidget::addTrack(const QString &path, TrackOrigin origin, int row)
{
    const QFileInfo info(path);
    if (!isMp3(info) || hasFileName(info.fileName())) {
        return false;
    }

    auto *track = new QListWidgetItem(info.fileName());
    track->setData(PathRole, info.absoluteFilePath());
    track->setData(OriginRole, static_cast<int>(origin));
    track->setFlags((track->flags() | Qt::ItemIsDragEnabled) & ~Qt::ItemIsDropEnabled);
    if (row >= 0 && row <= count()) {
        insertItem(row, track);
    } else {
        addItem(track);
    }
    return true;
}

void WatchListWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->source() == this || qobject_cast<QListWidget *>(event->source())) {
        event->acceptProposedAction();
        return;
    }
    QListWidget::dragEnterEvent(event);
}

void WatchListWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->source() == this || qobject_cast<QListWidget *>(event->source())) {
        event->acceptProposedAction();
        return;
    }
    QListWidget::dragMoveEvent(event);
}

void WatchListWidget::dropEvent(QDropEvent *event)
{
    if (event->source() == this) {
        moveSelectedTracks(dropRowForPosition(event->position().toPoint()));
        event->acceptProposedAction();
        emit playlistEdited();
        return;
    }

    auto *sourceList = qobject_cast<QListWidget *>(event->source());
    if (!sourceList) {
        event->ignore();
        return;
    }

    int added = 0;
    const int insertRow = dropRowForPosition(event->position().toPoint());

    const QList<QListWidgetItem *> selected = sourceList->selectedItems();
    for (QListWidgetItem *sourceItem : selected) {
        const QString path = sourceItem->data(PathRole).toString();
        if (!path.isEmpty() && addTrack(path, TrackOrigin::Local, insertRow + added)) {
            ++added;
        }
    }

    if (added > 0) {
        event->acceptProposedAction();
        emit playlistEdited();
    } else {
        event->ignore();
    }
}

int WatchListWidget::dropRowForPosition(const QPoint &position) const
{
    const QModelIndex index = indexAt(position);
    if (!index.isValid()) {
        return count();
    }

    const QRect itemRect = visualRect(index);
    if (position.y() > itemRect.center().y()) {
        return index.row() + 1;
    }
    return index.row();
}

void WatchListWidget::moveSelectedTracks(int targetRow)
{
    QList<int> selectedRows;
    selectedRows.reserve(selectedItems().size());
    for (QListWidgetItem *selectedItem : selectedItems()) {
        selectedRows.append(row(selectedItem));
    }
    std::sort(selectedRows.begin(), selectedRows.end());

    QList<QListWidgetItem *> movedItems;
    for (int i = selectedRows.size() - 1; i >= 0; --i) {
        const int selectedRow = selectedRows.at(i);
        if (selectedRow < targetRow) {
            --targetRow;
        }
        movedItems.prepend(takeItem(selectedRow));
    }

    targetRow = std::clamp(targetRow, 0, count());
    clearSelection();
    for (QListWidgetItem *movedItem : movedItems) {
        insertItem(targetRow, movedItem);
        movedItem->setSelected(true);
        ++targetRow;
    }
}
