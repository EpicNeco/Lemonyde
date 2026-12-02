#include "mainwindow.h"

#include "ui.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <QtConcurrent>

#include <memory>

namespace lemonyde {

LemonydeWindow::LemonydeWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("Lemonyde"));
    setWindowIcon(appIcon());
    resize(1040, 720);
    setMinimumSize(880, 600);
    setStyleSheet(loadStyleSheet());

    state_.flavor = detectRuntimeFlavor();
    state_.paths = AppPaths::forFlavor(state_.flavor);
    state_.fflags = loadFflags(state_.paths);

    buildUi();

    QTimer::singleShot(0, this, [this] {
        refreshRuntimeStatus();
        refreshRunning();
    });
}

void LemonydeWindow::buildUi() {
    auto* root = new QWidget(this);
    root->setObjectName(QStringLiteral("root"));
    auto* rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto* header = new QFrame(root);
    header->setObjectName(QStringLiteral("header"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(18, 10, 18, 10);
    headerLayout->setSpacing(10);

    auto* logo = new QLabel(header);
    logo->setPixmap(svgPixmap(QStringLiteral(":/lemonyde.svg"), 38));
    logo->setFixedSize(38, 38);
    logo->setScaledContents(true);
    headerLayout->addWidget(logo);

    headerLayout->addWidget(new HeadingLabel(QStringLiteral("Lemonyde"), 22, header));

    auto* tagline = makeMutedLabel(QStringLiteral("Mocktail bootstrapper for Linux"), header);
    tagline->setContentsMargins(4, 3, 0, 0);
    headerLayout->addWidget(tagline);
    headerLayout->addStretch(1);

    auto* version = makeMutedLabel(QStringLiteral("v%1").arg(QString::fromLatin1(kVersion)), header);
    headerLayout->addWidget(version);

    rootLayout->addWidget(header);

    auto* body = new QWidget(root);
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    categories_ = new QListWidget(body);
    categories_->setObjectName(QStringLiteral("categories"));
    categories_->setFixedWidth(214);
    categories_->setIconSize(QSize(18, 18));
    categories_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    categories_->setFocusPolicy(Qt::NoFocus);
    bodyLayout->addWidget(categories_);

    pages_ = new QStackedWidget(body);
    bodyLayout->addWidget(pages_, 1);

    rootLayout->addWidget(body, 1);

    addPage(QStringLiteral("Home"),
            simpleIcon(Icon::Home),
            buildHomePage());
    addPage(QStringLiteral("FFlags"),
            simpleIcon(Icon::FFlags),
            buildFflagsPage());
    addPage(QStringLiteral("Textures"),
            simpleIcon(Icon::Textures),
            buildTexturesPage());
    addPage(QStringLiteral("Settings"),
            simpleIcon(Icon::Settings),
            buildSettingsPage());
    addPage(QStringLiteral("Advanced"),
            simpleIcon(Icon::Advanced),
            buildAdvancedPage());
    addPage(QStringLiteral("About"),
            simpleIcon(Icon::About),
            buildAboutPage());

    connect(categories_, &QListWidget::currentRowChanged, this, [this](int index) {
        if (index >= 0) {
            pages_->setCurrentIndex(index);
        }
    });
    categories_->setCurrentRow(0);

    toast_ = new QLabel(root);
    toast_->setObjectName(QStringLiteral("toast"));
    toast_->setAlignment(Qt::AlignCenter);
    toast_->setWordWrap(true);
    toast_->hide();

    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, toast_, &QLabel::hide);

    setCentralWidget(root);
}

QWidget* LemonydeWindow::scrollPage(QWidget* content) {
    auto* scroll = new QScrollArea();
    scroll->setObjectName(QStringLiteral("pageScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    content->setObjectName(QStringLiteral("pageContent"));
    scroll->setWidget(content);
    return scroll;
}

void LemonydeWindow::addPage(const QString& title, const QIcon& icon, QWidget* page) {
    categories_->addItem(new QListWidgetItem(icon, title));
    pages_->addWidget(page);
}

void LemonydeWindow::showPage(int index) {
    if (categories_ && index >= 0 && index < categories_->count()) {
        categories_->setCurrentRow(index);
    }
}

void LemonydeWindow::showToast(const QString& message) {
    if (!toast_ || message.isEmpty()) {
        return;
    }
    toast_->setMaximumWidth(qMin(560, centralWidget()->width() - 64));
    toast_->setText(message);
    toast_->adjustSize();
    toast_->move((centralWidget()->width() - toast_->width()) / 2,
                 centralWidget()->height() - toast_->height() - 24);
    toast_->raise();
    toast_->show();
    toastTimer_->start(3200);
}

void LemonydeWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (toast_ && toast_->isVisible() && centralWidget()) {
        toast_->setMaximumWidth(qMin(560, centralWidget()->width() - 64));
        toast_->adjustSize();
        toast_->move((centralWidget()->width() - toast_->width()) / 2,
                     centralWidget()->height() - toast_->height() - 24);
    }
}

void LemonydeWindow::appendLog(QPlainTextEdit* log, const QString& text) {
    if (!log) {
        return;
    }
    log->appendPlainText(text);
    log->verticalScrollBar()->setValue(log->verticalScrollBar()->maximum());
}

void LemonydeWindow::runInLog(const QStringList& argv,
                              QPlainTextEdit* log,
                              std::function<void(int)> done) {
    runStreaming(argv, this,
                 [this, log](const QString& line) {
                     appendLog(log, line);
                 },
                 std::move(done));
}

void LemonydeWindow::openFolder(const QString& path) {
    QDir().mkpath(path);
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        showToast(QStringLiteral("Couldn't open folder"));
    }
}

void LemonydeWindow::confirm(const QString& title,
                             const QString& text,
                             const QString& okText,
                             std::function<void()> onOk) {
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::NoButton, this);
    auto* ok = box.addButton(okText, QMessageBox::AcceptRole);
    auto* cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.exec();
    if (box.clickedButton() == ok && onOk) {
        onOk();
    }
}

void LemonydeWindow::refreshRuntimeStatus() {
    const RuntimeFlavor flavor = detectRuntimeFlavor();
    state_.flavor = flavor;

    const bool installed = flavor != RuntimeFlavor::None;
    if (installed) {
        const QString version = flavorVersion(flavor);
        const QString kind = isNative(flavor) ? QStringLiteral("native package") : QStringLiteral("Flatpak");
        statusTitle_->setText(QStringLiteral("%1 is installed (%2)").arg(displayName(flavor), kind));
        statusSubtitle_->setText(version.isEmpty() ? QStringLiteral("Ready to launch")
                                                    : QStringLiteral("Version %1").arg(version));
        statusIcon_->setPixmap(iconPixmap(Icon::Check, 22, QColor(QStringLiteral("#9be23f"))));
        btnLaunch_->setVisible(true);
        btnInstall_->setVisible(false);
        btnUpdate_->setEnabled(true);
        btnUninstall_->setEnabled(true);
    } else {
        statusTitle_->setText(QStringLiteral("Runtime is not installed"));
        if (!nativePkgArgv(PkgOp::Install, RuntimeFlavor::None).isEmpty()) {
            statusSubtitle_->setText(QStringLiteral("Install it from your distro's package manager to get started"));
        } else if (flatpakPresent()) {
            statusSubtitle_->setText(QStringLiteral("Install it from Flathub to get started"));
        } else {
            statusSubtitle_->setText(QStringLiteral("Install it via your distro's package manager or Flatpak"));
        }
        statusIcon_->setPixmap(iconPixmap(Icon::Info, 22, QColor(QStringLiteral("#9a9aa3"))));
        btnLaunch_->setVisible(false);
        btnInstall_->setVisible(true);
        btnUpdate_->setEnabled(false);
        btnUninstall_->setEnabled(false);
    }
}

void LemonydeWindow::refreshRunning() {
    if (!runningLabel_) {
        return;
    }
    runningLabel_->setText(QStringLiteral("Checking…"));
    const int count = runningInstanceCount(state_.flavor);
    if (count == 0) {
        runningLabel_->setText(QStringLiteral("None running"));
    } else if (count == 1) {
        runningLabel_->setText(QStringLiteral("1 instance running"));
    } else {
        runningLabel_->setText(QStringLiteral("%1 instances running").arg(count));
    }
}

void LemonydeWindow::setRuntimeButtonsEnabled(bool enabled) {
    for (QPushButton* button : {btnLaunch_, btnInstall_, btnUpdate_, btnUninstall_}) {
        if (button) {
            button->setEnabled(enabled);
        }
    }
}

void LemonydeWindow::launchSingle() {
    const QStringList argv = launchArgv(state_.flavor);
    if (argv.isEmpty()) {
        return;
    }
    if (QProcess::startDetached(argv.first(), argv.mid(1))) {
        showToast(QStringLiteral("Launching %1…").arg(displayName(state_.flavor)));
    } else {
        showToast(QStringLiteral("Couldn't launch %1").arg(displayName(state_.flavor)));
    }
}

void LemonydeWindow::installRuntime() {
    QStringList argv = nativePkgArgv(PkgOp::Install, RuntimeFlavor::None);
    if (argv.isEmpty()) {
        argv = {QStringLiteral("flatpak"), QStringLiteral("install"), QStringLiteral("-y"),
                QStringLiteral("flathub"), QString::fromLatin1(kMocktailAppId)};
    }

    setRuntimeButtonsEnabled(false);
    appendLog(homeLog_, QStringLiteral("$ %1").arg(argv.join(QLatin1Char(' '))));
    runInLog(argv, homeLog_, [this](int code) {
        setRuntimeButtonsEnabled(true);
        showToast(code == 0 ? QStringLiteral("Runtime installed")
                            : QStringLiteral("Install failed — see activity log"));
        refreshRuntimeStatus();
    });
}

void LemonydeWindow::updateRuntime() {
    QStringList argv;
    if (isNative(state_.flavor)) {
        argv = nativePkgArgv(PkgOp::Update, state_.flavor);
        if (argv.isEmpty()) {
            showToast(QStringLiteral("No supported package manager found — update via your distro"));
            return;
        }
    } else {
        argv = {QStringLiteral("flatpak"), QStringLiteral("update"), QStringLiteral("-y"),
                appId(state_.flavor)};
    }

    setRuntimeButtonsEnabled(false);
    appendLog(homeLog_, QStringLiteral("$ %1").arg(argv.join(QLatin1Char(' '))));
    runInLog(argv, homeLog_, [this](int code) {
        setRuntimeButtonsEnabled(true);
        showToast(code == 0 ? QStringLiteral("Mocktail updated")
                            : QStringLiteral("Update finished with errors"));
        refreshRuntimeStatus();
    });
}

void LemonydeWindow::uninstallRuntime() {
    const QString kind = isNative(state_.flavor) ? QStringLiteral("native %1 package").arg(displayName(state_.flavor))
                                                 : QStringLiteral("%1 flatpak").arg(displayName(state_.flavor));
    const QString body = QStringLiteral(
                             "This removes the %1 (via your package manager). Your fflags.json "
                             "and config.yaml are kept unless you also clear them in Advanced.")
                             .arg(kind);

    confirm(QStringLiteral("Uninstall Mocktail?"), body, QStringLiteral("Uninstall"), [this] {
        QStringList argv;
        if (isNative(state_.flavor)) {
            argv = nativePkgArgv(PkgOp::Remove, state_.flavor);
            if (argv.isEmpty()) {
                showToast(QStringLiteral("No supported package manager found — uninstall via your distro"));
                return;
            }
        } else {
            argv = {QStringLiteral("flatpak"), QStringLiteral("uninstall"), QStringLiteral("-y"),
                    appId(state_.flavor)};
        }

        setRuntimeButtonsEnabled(false);
        appendLog(homeLog_, QStringLiteral("$ %1").arg(argv.join(QLatin1Char(' '))));
        runInLog(argv, homeLog_, [this](int code) {
            setRuntimeButtonsEnabled(true);
            showToast(code == 0 ? QStringLiteral("Mocktail uninstalled")
                                : QStringLiteral("Uninstall finished with errors"));
            refreshRuntimeStatus();
        });
    });
}

void LemonydeWindow::launchSlots() {
    const int count = instancesSpin_->value();
    if (count <= 0) {
        return;
    }
    appendLog(homeLog_, QStringLiteral("$ launching up to %1 Mocktail instance(s)…").arg(count));
    showToast(QStringLiteral("Launching up to %1 instance(s)…").arg(count));
    launchSlotStep(1, count);
}

void LemonydeWindow::launchSlotStep(int slot, int count) {
    if (slot > count) {
        return;
    }

    if (activeSlots_.contains(slot)) {
        appendLog(homeLog_,
                  QStringLiteral("Slot %1 is already running — close it before relaunching, skipping")
                      .arg(slot));
    } else {
        activeSlots_.insert(slot);
        const RuntimeFlavor flavor = state_.flavor;
        auto* watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, slot, flavor] {
            const QString error = watcher->result();
            watcher->deleteLater();
            if (!error.isEmpty()) {
                activeSlots_.remove(slot);
                appendLog(homeLog_, QStringLiteral("Slot %1 failed to launch: %2").arg(slot).arg(error));
                return;
            }

            QString startError;
            QProcess* process = createSlotProcess(slot, flavor, this, &startError);
            if (!process) {
                activeSlots_.remove(slot);
                appendLog(homeLog_, QStringLiteral("Slot %1 failed to launch: %2").arg(slot).arg(startError));
                return;
            }

            appendLog(homeLog_,
                      QStringLiteral("[slot %1] launched — complete its one-time sign-in/setup, "
                                     "it'll go straight to Roblox next time")
                          .arg(slot));
            attachSlotLogging(process, slot);
        });

        watcher->setFuture(QtConcurrent::run([flavor, slot]() -> QString {
            QString error;
            if (!prepareSlot(slot, flavor, &error)) {
                return error;
            }
            return {};
        }));
    }

    if (slot < count) {
        QTimer::singleShot(1500, this, [this, slot, count] {
            launchSlotStep(slot + 1, count);
        });
    } else {
        QTimer::singleShot(1200, this, &LemonydeWindow::refreshRunning);
    }
}

void LemonydeWindow::attachSlotLogging(QProcess* process, int slot) {
    auto buffer = std::make_shared<QString>();

    const auto flushLines = [this, process, slot, buffer] {
        *buffer += QString::fromLocal8Bit(process->readAll());
        int newline = -1;
        while ((newline = buffer->indexOf(QLatin1Char('\n'))) >= 0) {
            QString line = buffer->left(newline);
            buffer->remove(0, newline + 1);
            if (line.endsWith(QLatin1Char('\r'))) {
                line.chop(1);
            }
            appendLog(homeLog_, QStringLiteral("[slot %1] %2").arg(slot).arg(line));
        }
    };

    connect(process, &QProcess::readyRead, this, flushLines);
    connect(process, &QProcess::finished, this,
            [this, process, slot, buffer](int, QProcess::ExitStatus) {
                if (!buffer->isEmpty()) {
                    appendLog(homeLog_, QStringLiteral("[slot %1] %2").arg(slot).arg(*buffer));
                    buffer->clear();
                }
                activeSlots_.remove(slot);
                appendLog(homeLog_, QStringLiteral("Slot %1 closed — free to relaunch").arg(slot));
                refreshRunning();
                process->deleteLater();
            });
}

}  // namespace lemonyde
