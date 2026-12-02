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

QWidget* LemonydeWindow::buildTexturesPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);

    layout->addWidget(new HeadingLabel(QStringLiteral("Textures"), 24, page));

    auto* banner = new QLabel(
        QStringLiteral("Texture overrides are hash-named PNG files in config/mocktail/textures, "
                       "applied when Mocktail restarts. Clearing them (Advanced tab) removes every "
                       "override at once."),
        page);
    banner->setObjectName(QStringLiteral("warning"));
    banner->setWordWrap(true);
    layout->addWidget(banner);

    layout->addWidget(new HeadingLabel(QStringLiteral("Dump & Import"), 18, page));
    auto* workflowCard = makeCard(page);
    auto* workflowLayout = new QVBoxLayout(workflowCard);
    workflowLayout->setContentsMargins(18, 16, 18, 16);
    workflowLayout->setSpacing(14);

    auto addRow = [workflowCard, workflowLayout](const QString& title,
                                                  const QString& subtitle,
                                                  QWidget* action) {
        auto* row = new QHBoxLayout();
        row->setSpacing(12);
        auto* text = new QVBoxLayout();
        text->setSpacing(2);
        auto* titleLabel = new QLabel(title, workflowCard);
        titleLabel->setStyleSheet(QStringLiteral("font-weight:600;"));
        text->addWidget(titleLabel);
        auto* subtitleLabel = makeMutedLabel(subtitle, workflowCard);
        text->addWidget(subtitleLabel);
        row->addLayout(text, 1);
        row->addWidget(action, 0, Qt::AlignVCenter);
        workflowLayout->addLayout(row);
        return subtitleLabel;
    };

    auto* dumpButton = makeButton(QStringLiteral("Launch"), true, workflowCard);
    btnDumpLaunch_ = dumpButton;
    addRow(QStringLiteral("Launch With Texture Dumping"),
           QStringLiteral("Starts Mocktail writing every texture it loads to %1")
               .arg(state_.paths.textureDumps),
           dumpButton);

    auto* importButton = makeButton(QStringLiteral("Import"), false, workflowCard);
    importSubtitle_ = addRow(QStringLiteral("Import Dumped Textures"),
                             QStringLiteral("No dumped textures waiting — launch with dumping first"),
                             importButton);

    auto* refreshButton = makeIconButton(Icon::Refresh,
                                         QStringLiteral("Refresh"),
                                         workflowCard);
    activeSubtitle_ = addRow(QStringLiteral("Active Overrides"),
                             QStringLiteral("0 override file(s) in %1").arg(state_.paths.textureOverrides),
                             refreshButton);

    auto* openButton = makeIconButton(Icon::Folder,
                                      QStringLiteral("Open overrides folder"),
                                      workflowCard);
    addRow(QStringLiteral("Open Overrides Folder"),
           state_.paths.textureOverrides,
           openButton);

    layout->addWidget(workflowCard);

    auto* logCard = makeCard(page);
    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(10, 10, 10, 10);
    texturesLog_ = new QPlainTextEdit(logCard);
    texturesLog_->setObjectName(QStringLiteral("log"));
    texturesLog_->setReadOnly(true);
    texturesLog_->setMaximumBlockCount(4000);
    texturesLog_->setMinimumHeight(130);
    texturesLog_->setPlaceholderText(QStringLiteral("Texture dump output appears here."));
    logLayout->addWidget(texturesLog_);
    layout->addWidget(logCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("How It Works"), 18, page));
    auto* howCard = makeCard(page);
    auto* howLayout = new QVBoxLayout(howCard);
    howLayout->setContentsMargins(16, 14, 16, 14);
    auto* how = makeMutedLabel(
        QStringLiteral("1. Launch with dumping — Mocktail writes a hash-named PNG (hash_WxH.png) "
                       "copy of every texture it loads.\n"
                       "2. Browse the dumps folder and edit the textures you want in any image editor.\n"
                       "3. Import — each dump becomes hash.png in the overrides folder.\n"
                       "4. Restart Mocktail; that hash's texture is replaced wherever it appears.\n\n"
                       "Overrides are keyed by content, so a texture Roblox updates will no longer "
                       "match its dump."),
        howCard);
    howLayout->addWidget(how);
    layout->addWidget(howCard);

    connect(importButton, &QPushButton::clicked, this, [this] {
        int imported = 0;
        const QDir dumpDir(state_.paths.textureDumps);
        QDir().mkpath(state_.paths.textureOverrides);

        for (const QFileInfo& entry : dumpDir.entryInfoList(QDir::Files)) {
            const QString hash = parseDumpedTexture(entry.fileName());
            if (hash.isEmpty()) {
                continue;
            }
            const QString destination = state_.paths.textureOverrides + QLatin1Char('/') +
                                        hash + QStringLiteral(".png");
            QFile::remove(destination);
            if (QFile::copy(entry.absoluteFilePath(), destination)) {
                ++imported;
            }
        }

        refreshTextureCounts();
        if (imported == 0) {
            showToast(QStringLiteral("No dumped textures found — launch with dumping first"));
        } else {
            showToast(QStringLiteral("Imported %1 texture override(s) — restart Mocktail").arg(imported));
        }
    });

    connect(refreshButton, &QPushButton::clicked, this, &LemonydeWindow::refreshTextureCounts);
    connect(openButton, &QPushButton::clicked, this, [this] {
        openFolder(state_.paths.textureOverrides);
    });
    connect(dumpButton, &QPushButton::clicked, this, [this] {
        btnDumpLaunch_->setEnabled(false);
        const QStringList argv = launchArgv(state_.flavor, state_.paths.textureDumps);
        appendLog(texturesLog_, QStringLiteral("$ %1").arg(argv.join(QLatin1Char(' '))));
        runInLog(argv, texturesLog_, [this](int code) {
            btnDumpLaunch_->setEnabled(true);
            if (code == 0) {
                showToast(QStringLiteral("Mocktail closed — pick textures to import below"));
            } else {
                showToast(QStringLiteral("Dump session ended — see the log above"));
            }
            refreshTextureCounts();
        });
    });

    refreshTextureCounts();
    layout->addStretch(1);
    return scrollPage(page);
}

void LemonydeWindow::refreshTextureCounts() {
    if (!importSubtitle_ || !activeSubtitle_) {
        return;
    }

    int dumped = 0;
    const QDir dumpDir(state_.paths.textureDumps);
    for (const QFileInfo& entry : dumpDir.entryInfoList(QDir::Files)) {
        if (!parseDumpedTexture(entry.fileName()).isEmpty()) {
            ++dumped;
        }
    }

    int active = 0;
    const QDir textureDir(state_.paths.textureOverrides);
    for (const QFileInfo& entry : textureDir.entryInfoList(QDir::Files)) {
        if (entry.suffix().compare(QStringLiteral("png"), Qt::CaseInsensitive) == 0) {
            ++active;
        }
    }

    if (dumped == 0) {
        importSubtitle_->setText(QStringLiteral("No dumped textures waiting — launch with dumping first"));
    } else {
        importSubtitle_->setText(
            QStringLiteral("%1 dumped texture(s) waiting — copies each to textures/ as hash.png")
                .arg(dumped));
    }
    activeSubtitle_->setText(
        QStringLiteral("%1 override file(s) in %2").arg(active).arg(state_.paths.textureOverrides));
}

}  // namespace lemonyde
