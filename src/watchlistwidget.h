#pragma once

#include <QListWidget>

enum class TrackOrigin {
    Local = 0,
    Watch = 1,
};

class WatchListWidget final : public QListWidget {
    Q_OBJECT

public:
    explicit WatchListWidget(QWidget *parent = nullptr);

    bool hasFileName(const QString &fileName) const;
    bool addTrack(const QString &path, TrackOrigin origin, int row = -1);

signals:
    void playlistEdited();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    int dropRowForPosition(const QPoint &position) const;
    void moveSelectedTracks(int targetRow);
};
