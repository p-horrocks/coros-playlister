#include "mainwindow.h"

#include "ui_mainwindow.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QSettings>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>

namespace {

constexpr int PathRole = Qt::UserRole + 1;

bool isMp3(const QFileInfo &fileInfo)
{
    return fileInfo.isFile() && fileInfo.suffix().compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0;
}

QString musicPathForWatchRoot(const QString &watchRoot)
{
    return QDir(watchRoot).filePath(QStringLiteral("Music"));
}

QStringList mp3FilePaths(const QString &directory)
{
    QStringList paths;
    QDir dir(directory);
    const QFileInfoList entries = dir.entryInfoList(
        QStringList{QStringLiteral("*.mp3"), QStringLiteral("*.MP3")},
        QDir::Files | QDir::Readable,
        QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo &entry : entries) {
        if (isMp3(entry)) {
            paths.append(entry.absoluteFilePath());
        }
    }

    paths.removeDuplicates();
    paths.sort(Qt::CaseInsensitive);
    return paths;
}

QFileInfoList watchMp3FileInfos(const QString &directory)
{
    QDir dir(directory);
    QFileInfoList entries = dir.entryInfoList(
        QStringList{QStringLiteral("*.mp3"), QStringLiteral("*.MP3")},
        QDir::Files | QDir::Readable,
        QDir::Name | QDir::IgnoreCase);

    entries.erase(
        std::remove_if(entries.begin(), entries.end(), [](const QFileInfo &entry) { return !isMp3(entry); }),
        entries.end());

    std::sort(entries.begin(), entries.end(), [](const QFileInfo &left, const QFileInfo &right) {
        const QDateTime leftTime = left.lastModified();
        const QDateTime rightTime = right.lastModified();
        if (leftTime != rightTime) {
            return leftTime < rightTime;
        }
        return left.fileName().compare(right.fileName(), Qt::CaseInsensitive) < 0;
    });

    return entries;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui_(new Ui::MainWindow)
{
    ui_->setupUi(this);

    connect(ui_->chooseLocalDirectoryButton, &QPushButton::clicked, this, &MainWindow::chooseLocalDirectory);
    connect(ui_->chooseWatchDirectoryButton, &QPushButton::clicked, this, &MainWindow::chooseWatchDirectory);
    connect(ui_->refreshButton, &QPushButton::clicked, this, &MainWindow::refreshAll);
    connect(ui_->removeButton, &QPushButton::clicked, this, &MainWindow::removeSelectedWatchTracks);
    connect(ui_->applyButton, &QPushButton::clicked, this, &MainWindow::applyChanges);
    connect(ui_->watchList, &WatchListWidget::playlistEdited, this, &MainWindow::markDirty);

    loadSettings();
    refreshAll();
    setDirty(false);
}

MainWindow::~MainWindow()
{
    delete ui_;
}

void MainWindow::loadSettings()
{
    QSettings settings(QStringLiteral("CorosPlaylister"), QStringLiteral("CorosPlaylister"));
    localDirectory_ = settings.value(QStringLiteral("localDirectory")).toString();
    watchRootDirectory_ = settings.value(QStringLiteral("watchRootDirectory")).toString();
}

void MainWindow::saveSettings() const
{
    QSettings settings(QStringLiteral("CorosPlaylister"), QStringLiteral("CorosPlaylister"));
    settings.setValue(QStringLiteral("localDirectory"), localDirectory_);
    settings.setValue(QStringLiteral("watchRootDirectory"), watchRootDirectory_);
}

void MainWindow::chooseLocalDirectory()
{
    const QString chosen = QFileDialog::getExistingDirectory(this, QStringLiteral("Choose local MP3 directory"), localDirectory_);
    if (chosen.isEmpty()) {
        return;
    }

    localDirectory_ = chosen;
    saveSettings();
    refreshLocal();
}

void MainWindow::chooseWatchDirectory()
{
    const QString chosen = QFileDialog::getExistingDirectory(this, QStringLiteral("Choose watch mount directory"), watchRootDirectory_);
    if (chosen.isEmpty()) {
        return;
    }

    watchRootDirectory_ = chosen;
    saveSettings();
    refreshWatch();
    setDirty(false);
}

void MainWindow::refreshAll()
{
    refreshLocal();
    refreshWatch();
    setDirty(false);
}

void MainWindow::refreshLocal()
{
    ui_->localList->clear();
    ui_->localPathLabel->setText(localDirectory_.isEmpty() ? QStringLiteral("No local directory selected") : localDirectory_);

    if (localDirectory_.isEmpty()) {
        return;
    }

    const QDir dir(localDirectory_);
    if (!dir.exists()) {
        ui_->statusLabel->setText(QStringLiteral("Local directory does not exist."));
        return;
    }

    for (const QString &path : mp3FilePaths(localDirectory_)) {
        const QFileInfo info(path);
        auto *item = new QListWidgetItem(info.fileName(), ui_->localList);
        item->setData(PathRole, info.absoluteFilePath());
        item->setFlags((item->flags() | Qt::ItemIsDragEnabled) & ~Qt::ItemIsEditable);
    }
}

void MainWindow::refreshWatch()
{
    ui_->watchList->clear();
    const QString displayPath = watchRootDirectory_.isEmpty()
        ? QStringLiteral("No watch directory selected")
        : QStringLiteral("%1/Music").arg(watchRootDirectory_);
    ui_->watchPathLabel->setText(displayPath);

    if (watchRootDirectory_.isEmpty()) {
        return;
    }

    const QDir root(watchRootDirectory_);
    if (!root.exists()) {
        ui_->statusLabel->setText(QStringLiteral("Watch directory does not exist."));
        return;
    }

    const QString musicPath = musicPathForWatchRoot(watchRootDirectory_);
    const QDir musicDir(musicPath);
    if (!musicDir.exists()) {
        ui_->statusLabel->setText(QStringLiteral("Watch Music directory will be created when changes are applied."));
        return;
    }

    for (const QFileInfo &track : watchMp3FileInfos(musicPath)) {
        ui_->watchList->addTrack(track.absoluteFilePath(), TrackOrigin::Watch);
    }
}

void MainWindow::removeSelectedWatchTracks()
{
    const QList<QListWidgetItem *> selected = ui_->watchList->selectedItems();
    for (QListWidgetItem *item : selected) {
        delete item;
    }
    if (!selected.isEmpty()) {
        markDirty();
    }
}

void MainWindow::markDirty()
{
    setDirty(true);
}

void MainWindow::setDirty(bool dirty)
{
    dirty_ = dirty;
    ui_->applyButton->setEnabled(dirty_);
    ui_->statusLabel->setText(dirty_ ? QStringLiteral("Pending changes.") : QStringLiteral("No pending changes."));
}

bool MainWindow::validateBeforeApply()
{
    if (watchRootDirectory_.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("No watch directory"), QStringLiteral("Choose the watch mount directory first."));
        return false;
    }

    QDir root(watchRootDirectory_);
    if (!root.exists()) {
        QMessageBox::warning(this, QStringLiteral("Missing watch directory"), QStringLiteral("The selected watch mount directory does not exist."));
        return false;
    }

    QSet<QString> names;
    for (int row = 0; row < ui_->watchList->count(); ++row) {
        const QString lowerName = ui_->watchList->item(row)->text().toLower();
        if (names.contains(lowerName)) {
            QMessageBox::warning(this, QStringLiteral("Duplicate track"), QStringLiteral("The watch playlist contains duplicate filenames."));
            return false;
        }
        names.insert(lowerName);
    }

    return true;
}

void MainWindow::applyChanges()
{
    if (!validateBeforeApply()) {
        return;
    }

    const QString musicPath = musicPathForWatchRoot(watchRootDirectory_);
    QDir root(watchRootDirectory_);
    if (!root.mkpath(QStringLiteral("Music"))) {
        QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Could not create the watch Music directory."));
        return;
    }

    QTemporaryDir stagingDir;
    if (!stagingDir.isValid()) {
        QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Could not create a temporary staging directory."));
        return;
    }

    QStringList stagedPaths;
    for (int row = 0; row < ui_->watchList->count(); ++row) {
        QListWidgetItem *item = ui_->watchList->item(row);
        const QString sourcePath = item->data(PathRole).toString();
        const QFileInfo sourceInfo(sourcePath);
        if (!sourceInfo.exists() || !sourceInfo.isFile()) {
            QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Missing source file: %1").arg(sourcePath));
            return;
        }

        const QString stagedPath = QDir(stagingDir.path()).filePath(QStringLiteral("%1_%2").arg(row, 5, 10, QLatin1Char('0')).arg(item->text()));
        if (!QFile::copy(sourcePath, stagedPath)) {
            QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Could not stage: %1").arg(sourceInfo.fileName()));
            return;
        }
        stagedPaths.append(stagedPath);
    }

    const QStringList currentWatchMp3s = mp3FilePaths(musicPath);
    for (const QString &watchPath : currentWatchMp3s) {
        if (!QFile::remove(watchPath)) {
            QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Could not remove existing watch file: %1").arg(watchPath));
            return;
        }
    }

    const QDateTime baseTime = QDateTime::currentDateTimeUtc().addSecs(-ui_->watchList->count() * 2);
    for (int row = 0; row < ui_->watchList->count(); ++row) {
        const QString destinationPath = QDir(musicPath).filePath(ui_->watchList->item(row)->text());
        if (!QFile::copy(stagedPaths.at(row), destinationPath)) {
            QMessageBox::critical(this, QStringLiteral("Apply failed"), QStringLiteral("Could not copy to watch: %1").arg(destinationPath));
            return;
        }

        QFile destination(destinationPath);
        const QDateTime trackTime = baseTime.addSecs(row * 2);
        destination.setFileTime(trackTime, QFileDevice::FileAccessTime);
        destination.setFileTime(trackTime, QFileDevice::FileModificationTime);
        destination.setFileTime(trackTime, QFileDevice::FileBirthTime);
    }

    refreshWatch();
    setDirty(false);
    QMessageBox::information(this, QStringLiteral("Apply complete"), QStringLiteral("The watch playlist has been updated."));
}
