#pragma once

#include "backend.h"

#include <QJsonObject>
#include <QMainWindow>
#include <QSet>

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QResizeEvent;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTimer;

namespace lemonyde {

class LemonydeWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit LemonydeWindow(QWidget* parent = nullptr);

    void showToast(const QString& message);
    void showPage(int index);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    struct State {
        AppPaths paths;
        QJsonObject fflags;
        RuntimeFlavor flavor = RuntimeFlavor::None;
    };

    void buildUi();
    QWidget* scrollPage(QWidget* content);
    void addPage(const QString& title, const QIcon& icon, QWidget* page);

    QWidget* buildHomePage();
    QWidget* buildFflagsPage();
    QWidget* buildTexturesPage();
    QWidget* buildSettingsPage();
    QWidget* buildAdvancedPage();
    QWidget* buildAboutPage();

    void refreshRuntimeStatus();
    void refreshRunning();
    void refreshFflagsTable();
    void refreshTextureCounts();
    void loadSettingsFields();

    void appendLog(QPlainTextEdit* log, const QString& text);
    void runInLog(const QStringList& argv,
                  QPlainTextEdit* log,
                  std::function<void(int)> done = {});
    void openFolder(const QString& path);
    void confirm(const QString& title,
                 const QString& text,
                 const QString& okText,
                 std::function<void()> onOk);

    void launchSingle();
    void installRuntime();
    void updateRuntime();
    void uninstallRuntime();
    void setRuntimeButtonsEnabled(bool enabled);

    void launchSlots();
    void launchSlotStep(int slot, int count);
    void attachSlotLogging(QProcess* process, int slot);

    State state_;

    QListWidget* categories_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QLabel* toast_ = nullptr;
    QTimer* toastTimer_ = nullptr;

    QLabel* statusIcon_ = nullptr;
    QLabel* statusTitle_ = nullptr;
    QLabel* statusSubtitle_ = nullptr;
    QPushButton* btnLaunch_ = nullptr;
    QPushButton* btnInstall_ = nullptr;
    QPushButton* btnUpdate_ = nullptr;
    QPushButton* btnUninstall_ = nullptr;
    QSpinBox* instancesSpin_ = nullptr;
    QLabel* runningLabel_ = nullptr;
    QPushButton* btnRefreshRunning_ = nullptr;
    QPushButton* btnLaunchInstances_ = nullptr;
    QPlainTextEdit* homeLog_ = nullptr;
    QSet<int> activeSlots_;

    QTableWidget* fflagsTable_ = nullptr;
    bool updatingFflagsTable_ = false;

    QLabel* importSubtitle_ = nullptr;
    QLabel* activeSubtitle_ = nullptr;
    QPlainTextEdit* texturesLog_ = nullptr;
    QPushButton* btnDumpLaunch_ = nullptr;

    QComboBox* backendCombo_ = nullptr;
    QCheckBox* hidpiCheck_ = nullptr;
    QLineEdit* devicePreset_ = nullptr;
    QComboBox* themeCombo_ = nullptr;

    QPlainTextEdit* advancedLog_ = nullptr;
};

}  // namespace lemonyde
