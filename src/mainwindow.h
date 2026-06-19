#pragma once

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void loadSettings();
    void saveSettings() const;
    void chooseLocalDirectory();
    void chooseWatchDirectory();
    void refreshAll();
    void refreshLocal();
    void refreshWatch();
    void removeSelectedWatchTracks();
    void markDirty();
    void setDirty(bool dirty);
    bool validateBeforeApply();
    void applyChanges();

    Ui::MainWindow *ui_ = nullptr;
    QString localDirectory_;
    QString watchRootDirectory_;
    bool dirty_ = false;
};
