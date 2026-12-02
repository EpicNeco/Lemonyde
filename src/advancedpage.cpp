#include "mainwindow.h"

#include "ui.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace lemonyde {

QWidget* LemonydeWindow::buildAdvancedPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);

    layout->addWidget(new HeadingLabel(QStringLiteral("Advanced"), 24, page));

    layout->addWidget(new HeadingLabel(QStringLiteral("Files & Folders"), 18, page));
    auto* foldersCard = makeCard(page);
    auto* foldersLayout = new QVBoxLayout(foldersCard);
    foldersLayout->setContentsMargins(18, 16, 18, 16);
    foldersLayout->setSpacing(12);

    auto addFolderRow = [this, foldersCard, foldersLayout](const QString& title,
                                                          const QString& path) {
        auto* row = new QHBoxLayout();
        row->setSpacing(12);
        auto* text = new QVBoxLayout();
        text->setSpacing(2);
        auto* titleLabel = new QLabel(title, foldersCard);
        titleLabel->setStyleSheet(QStringLiteral("font-weight:600;"));
        text->addWidget(titleLabel);
        text->addWidget(makeMutedLabel(path, foldersCard));
        row->addLayout(text, 1);

        auto* openButton = makeIconButton(Icon::Folder,
                                          QStringLiteral("Open folder"),
                                          foldersCard);
        connect(openButton, &QPushButton::clicked, this, [this, path] { openFolder(path); });
        row->addWidget(openButton, 0, Qt::AlignVCenter);
        foldersLayout->addLayout(row);
    };

    addFolderRow(QStringLiteral("Open Config Folder"), state_.paths.configDir);
    addFolderRow(QStringLiteral("Open Data Folder"), state_.paths.dataDir);
    addFolderRow(QStringLiteral("Open Instances Folder"), instancesDir());
    layout->addWidget(foldersCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("Maintenance"), 18, page));
    auto* maintenanceCard = makeCard(page);
    auto* maintenanceLayout = new QVBoxLayout(maintenanceCard);
    maintenanceLayout->setContentsMargins(18, 16, 18, 16);
    maintenanceLayout->setSpacing(12);

    auto addMaintenanceRow = [this, maintenanceCard, maintenanceLayout](
                                 const QString& title,
                                 const QString& subtitle,
                                 const QString& buttonText,
                                 bool danger,
                                 std::function<void()> action) {
        auto* row = new QHBoxLayout();
        row->setSpacing(12);
        auto* text = new QVBoxLayout();
        text->setSpacing(2);
        auto* titleLabel = new QLabel(title, maintenanceCard);
        titleLabel->setStyleSheet(QStringLiteral("font-weight:600;"));
        text->addWidget(titleLabel);
        text->addWidget(makeMutedLabel(subtitle, maintenanceCard));
        row->addLayout(text, 1);

        auto* button = makeButton(buttonText, false, maintenanceCard);
        button->setProperty("danger", danger);
        connect(button, &QPushButton::clicked, this, action);
        row->addWidget(button, 0, Qt::AlignVCenter);
        maintenanceLayout->addLayout(row);
    };

    addMaintenanceRow(
        QStringLiteral("Clear Texture Overrides"),
        QStringLiteral("Removes custom texture overrides and dumped textures."),
        QStringLiteral("Clear"),
        true,
        [this] {
            const QString body = QStringLiteral("This deletes:\n%1\n%2")
                                     .arg(state_.paths.textureOverrides, state_.paths.textureDumps);
            confirm(QStringLiteral("Clear texture overrides?"), body, QStringLiteral("Clear"), [this] {
                bool cleared = false;
                for (const QString& directory : {state_.paths.textureOverrides, state_.paths.textureDumps}) {
                    if (QFileInfo::exists(directory)) {
                        QDir(directory).removeRecursively();
                        appendLog(advancedLog_, QStringLiteral("Removed %1").arg(directory));
                        cleared = true;
                    }
                }
                refreshTextureCounts();
                showToast(cleared ? QStringLiteral("Texture overrides cleared")
                                  : QStringLiteral("Nothing to clear"));
            });
        });

    addMaintenanceRow(
        QStringLiteral("Reset FFlags & Config"),
        QStringLiteral("Deletes fflags.json and config.yaml — Mocktail regenerates defaults on "
                       "next launch."),
        QStringLiteral("Reset"),
        true,
        [this] {
            confirm(QStringLiteral("Reset FFlags & config?"),
                    QStringLiteral("This deletes fflags.json and config.yaml. Mocktail will "
                                   "regenerate defaults on next launch."),
                    QStringLiteral("Reset"), [this] {
                        for (const QString& file : {state_.paths.fflagsFile, state_.paths.settingsFile}) {
                            if (QFileInfo::exists(file)) {
                                QFile::remove(file);
                                appendLog(advancedLog_, QStringLiteral("Deleted %1").arg(file));
                            }
                        }
                        state_.fflags = QJsonObject();
                        refreshFflagsTable();
                        loadSettingsFields();
                        showToast(QStringLiteral("Mocktail config reset"));
                    });
        });

    layout->addWidget(maintenanceCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("Advanced Log"), 18, page));
    auto* logCard = makeCard(page);
    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(10, 10, 10, 10);
    advancedLog_ = new QPlainTextEdit(logCard);
    advancedLog_->setObjectName(QStringLiteral("log"));
    advancedLog_->setReadOnly(true);
    advancedLog_->setMaximumBlockCount(4000);
    advancedLog_->setMinimumHeight(160);
    advancedLog_->setPlaceholderText(QStringLiteral("Maintenance actions appear here."));
    logLayout->addWidget(advancedLog_);
    layout->addWidget(logCard);

    layout->addStretch(1);
    return scrollPage(page);
}

}  // namespace lemonyde
