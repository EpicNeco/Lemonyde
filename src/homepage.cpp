#include "mainwindow.h"

#include "ui.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lemonyde {

QWidget* LemonydeWindow::buildHomePage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);

    auto* hero = makeCard(page);
    auto* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(24, 22, 24, 22);
    heroLayout->setSpacing(8);
    heroLayout->setAlignment(Qt::AlignHCenter);

    auto* logo = new QLabel(hero);
    logo->setPixmap(svgPixmap(QStringLiteral(":/lemonyde.svg"), 92));
    logo->setFixedSize(92, 92);
    logo->setScaledContents(true);
    heroLayout->addWidget(logo, 0, Qt::AlignHCenter);
    heroLayout->addWidget(new HeadingLabel(QStringLiteral("Lemonyde"), 30, hero), 0, Qt::AlignHCenter);

    auto* tagline = makeMutedLabel(QStringLiteral("A community bootstrapper for Mocktail (Roblox on Linux)"), hero);
    tagline->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(tagline);
    layout->addWidget(hero);

    auto* statusCard = makeCard(page);
    auto* statusLayout = new QVBoxLayout(statusCard);
    statusLayout->setContentsMargins(18, 16, 18, 16);
    statusLayout->setSpacing(12);

    auto* statusRow = new QHBoxLayout();
    statusRow->setSpacing(12);
    statusIcon_ = new QLabel(statusCard);
    statusIcon_->setFixedSize(24, 24);
    statusIcon_->setAlignment(Qt::AlignCenter);
    statusRow->addWidget(statusIcon_, 0, Qt::AlignTop);

    auto* statusText = new QVBoxLayout();
    statusText->setSpacing(2);
    statusTitle_ = new QLabel(QStringLiteral("Checking Mocktail installation…"), statusCard);
    statusTitle_->setStyleSheet(QStringLiteral("font-weight:600;"));
    statusSubtitle_ = makeMutedLabel(QString(), statusCard);
    statusText->addWidget(statusTitle_);
    statusText->addWidget(statusSubtitle_);
    statusRow->addLayout(statusText, 1);

    btnLaunch_ = makeButton(QStringLiteral("Launch Mocktail"), true, statusCard);
    btnInstall_ = makeButton(QStringLiteral("Install Mocktail"), true, statusCard);
    btnUpdate_ = makeButton(QStringLiteral("Update"), false, statusCard);
    btnUninstall_ = makeButton(QStringLiteral("Uninstall"), false, statusCard);
    btnUninstall_->setProperty("danger", true);
    statusRow->addWidget(btnLaunch_);
    statusRow->addWidget(btnInstall_);
    statusRow->addWidget(btnUpdate_);
    statusRow->addWidget(btnUninstall_);
    statusLayout->addLayout(statusRow);

    connect(btnLaunch_, &QPushButton::clicked, this, &LemonydeWindow::launchSingle);
    connect(btnInstall_, &QPushButton::clicked, this, &LemonydeWindow::installRuntime);
    connect(btnUpdate_, &QPushButton::clicked, this, &LemonydeWindow::updateRuntime);
    connect(btnUninstall_, &QPushButton::clicked, this, &LemonydeWindow::uninstallRuntime);
    layout->addWidget(statusCard);

    auto* warning = new QLabel(
        QStringLiteral("Running multiple instances goes against Roblox's rules and risks an "
                       "anti-cheat flag on your account. Use at your own risk."),
        page);
    warning->setObjectName(QStringLiteral("warning"));
    warning->setWordWrap(true);
    layout->addWidget(warning);

    layout->addWidget(new HeadingLabel(QStringLiteral("Multi-Instance Launch"), 18, page));

    auto* multiCard = makeCard(page);
    auto* multiLayout = new QGridLayout(multiCard);
    multiLayout->setContentsMargins(18, 16, 18, 16);
    multiLayout->setHorizontalSpacing(14);
    multiLayout->setVerticalSpacing(6);

    auto* instancesTitle = new QLabel(QStringLiteral("Instances to launch"), multiCard);
    instancesTitle->setStyleSheet(QStringLiteral("font-weight:600;"));
    instancesSpin_ = new QSpinBox(multiCard);
    instancesSpin_->setRange(1, 6);
    instancesSpin_->setValue(1);
    instancesSpin_->setFixedWidth(86);
    multiLayout->addWidget(instancesTitle, 0, 0);
    multiLayout->addWidget(instancesSpin_, 0, 2, Qt::AlignRight);

    auto* instancesHint = makeMutedLabel(
        QStringLiteral("Slot 1, Slot 2, … — separate accounts, separate windows. Each slot gets its "
                       "own isolated config, data and login folder."),
        multiCard);
    multiLayout->addWidget(instancesHint, 1, 0, 1, 3);

    auto* runningTitle = new QLabel(QStringLiteral("Currently running"), multiCard);
    runningTitle->setStyleSheet(QStringLiteral("font-weight:600;"));
    runningLabel_ = makeMutedLabel(QStringLiteral("—"), multiCard);
    btnRefreshRunning_ = makeIconButton(Icon::Refresh,
                                        QStringLiteral("Refresh"),
                                        multiCard);
    multiLayout->addWidget(runningTitle, 2, 0);
    multiLayout->addWidget(runningLabel_, 2, 1);
    multiLayout->addWidget(btnRefreshRunning_, 2, 2, Qt::AlignRight);

    connect(btnRefreshRunning_, &QPushButton::clicked, this, &LemonydeWindow::refreshRunning);
    layout->addWidget(multiCard);

    btnLaunchInstances_ = makeButton(QStringLiteral("Launch Instances"), true, page);
    btnLaunchInstances_->setMinimumWidth(180);
    connect(btnLaunchInstances_, &QPushButton::clicked, this, &LemonydeWindow::launchSlots);
    layout->addWidget(btnLaunchInstances_, 0, Qt::AlignHCenter);

    layout->addWidget(new HeadingLabel(QStringLiteral("Activity Log"), 18, page));
    auto* logCard = makeCard(page);
    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(10, 10, 10, 10);
    homeLog_ = new QPlainTextEdit(logCard);
    homeLog_->setObjectName(QStringLiteral("log"));
    homeLog_->setReadOnly(true);
    homeLog_->setMaximumBlockCount(4000);
    homeLog_->setMinimumHeight(150);
    homeLog_->setPlaceholderText(QStringLiteral("Install, update and launch output appears here."));
    logLayout->addWidget(homeLog_);
    layout->addWidget(logCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("Quick Actions"), 18, page));
    auto* quickCard = makeCard(page);
    auto* quickLayout = new QHBoxLayout(quickCard);
    quickLayout->setContentsMargins(14, 12, 14, 12);
    quickLayout->setSpacing(10);

    auto* fflagsButton = makeButton(QStringLiteral("FastFlag Editor"), false, quickCard);
    fflagsButton->setToolTip(QStringLiteral("Tune graphics, LOD & stability flags"));
    auto* settingsButton = makeButton(QStringLiteral("Wrapper Settings"), false, quickCard);
    settingsButton->setToolTip(QStringLiteral("Graphics backend, HiDPI, device preset"));
    connect(fflagsButton, &QPushButton::clicked, this, [this] { showPage(1); });
    connect(settingsButton, &QPushButton::clicked, this, [this] { showPage(3); });
    quickLayout->addWidget(fflagsButton);
    quickLayout->addWidget(settingsButton);
    quickLayout->addStretch(1);
    layout->addWidget(quickCard);

    layout->addStretch(1);
    return scrollPage(page);
}

}  // namespace lemonyde
