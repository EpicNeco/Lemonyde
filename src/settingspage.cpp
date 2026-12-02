#include "mainwindow.h"

#include "ui.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace lemonyde {

namespace {
const QStringList kBackends = {
    QStringLiteral("direct-vulkan"),
    QStringLiteral("opengl"),
    QStringLiteral("system"),
    QStringLiteral("angle-vulkan"),
};
const QStringList kThemes = {
    QStringLiteral("roblox"),
    QStringLiteral("dark"),
    QStringLiteral("light"),
    QStringLiteral("system"),
};
}  // namespace

QWidget* LemonydeWindow::buildSettingsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);

    layout->addWidget(new HeadingLabel(QStringLiteral("Settings"), 24, page));

    auto* banner = new QLabel(
        QStringLiteral("These map to keys in Mocktail's config.yaml, which Mocktail reads on its "
                       "next launch."),
        page);
    banner->setObjectName(QStringLiteral("warning"));
    banner->setWordWrap(true);
    layout->addWidget(banner);

    layout->addWidget(new HeadingLabel(QStringLiteral("Rendering & Display"), 18, page));
    auto* renderingCard = makeCard(page);
    auto* renderingLayout = new QVBoxLayout(renderingCard);
    renderingLayout->setContentsMargins(18, 16, 18, 16);
    renderingLayout->setSpacing(10);

    auto* backendForm = new QFormLayout();
    backendForm->setHorizontalSpacing(18);
    backendForm->setVerticalSpacing(10);
    backendCombo_ = new QComboBox(renderingCard);
    backendCombo_->addItems(kBackends);
    backendCombo_->setMinimumWidth(250);
    backendForm->addRow(QStringLiteral("Graphics Backend"), backendCombo_);
    renderingLayout->addLayout(backendForm);
    renderingLayout->addWidget(makeMutedLabel(
        QStringLiteral("graphics.backend — try opengl if Vulkan causes black screens or crashes."),
        renderingCard));

    hidpiCheck_ = new QCheckBox(QStringLiteral("Enable HiDPI"), renderingCard);
    renderingLayout->addWidget(hidpiCheck_);
    renderingLayout->addWidget(makeMutedLabel(
        QStringLiteral("window.high_dpi — render at physical display-pixel density for sharper "
                       "high-DPI output."),
        renderingCard));
    layout->addWidget(renderingCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("Device & Appearance"), 18, page));
    auto* deviceCard = makeCard(page);
    auto* deviceLayout = new QVBoxLayout(deviceCard);
    deviceLayout->setContentsMargins(18, 16, 18, 16);
    deviceLayout->setSpacing(10);

    auto* deviceForm = new QFormLayout();
    deviceForm->setHorizontalSpacing(18);
    deviceForm->setVerticalSpacing(10);
    devicePreset_ = new QLineEdit(deviceCard);
    devicePreset_->setPlaceholderText(QStringLiteral("pc-windows-11"));
    deviceForm->addRow(QStringLiteral("Device preset"), devicePreset_);
    themeCombo_ = new QComboBox(deviceCard);
    themeCombo_->addItems(kThemes);
    themeCombo_->setMinimumWidth(250);
    deviceForm->addRow(QStringLiteral("Theme"), themeCombo_);
    deviceLayout->addLayout(deviceForm);
    deviceLayout->addWidget(makeMutedLabel(
        QStringLiteral("The device line decides which client profile Roblox sees. Presets: "
                       "pc-windows-11, mobile-pixel-7, console-ps5 — or the short aliases pc, "
                       "mobile, console. appearance.theme — roblox keeps Roblox's saved account theme."),
        deviceCard));
    layout->addWidget(deviceCard);

    auto* saveBar = new QHBoxLayout();
    saveBar->addStretch(1);
    auto* saveButton = makeButton(QStringLiteral("Save Settings"), true, page);
    saveBar->addWidget(saveButton);
    layout->addLayout(saveBar);

    connect(saveButton, &QPushButton::clicked, this, [this] {
        QFile source(state_.paths.settingsFile);
        QString text;
        if (source.open(QIODevice::ReadOnly)) {
            text = QString::fromUtf8(source.readAll());
        }

        text = yamlSet(text, {QStringLiteral("graphics"), QStringLiteral("backend")},
                       backendCombo_->currentText());
        text = yamlSet(text, {QStringLiteral("window"), QStringLiteral("high_dpi")},
                       hidpiCheck_->isChecked() ? QStringLiteral("true") : QStringLiteral("false"));

        const QString device = devicePreset_->text().trimmed();
        if (!device.isEmpty()) {
            text = yamlSet(text, {QStringLiteral("device")}, device);
        }
        text = yamlSet(text, {QStringLiteral("appearance"), QStringLiteral("theme")},
                       themeCombo_->currentText());

        QDir().mkpath(state_.paths.configDir);
        if (QFileInfo::exists(state_.paths.settingsFile)) {
            QFile::remove(state_.paths.settingsFile + QStringLiteral(".bak"));
            QFile::copy(state_.paths.settingsFile, state_.paths.settingsFile + QStringLiteral(".bak"));
        }

        QFile destination(state_.paths.settingsFile);
        if (!destination.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            showToast(QStringLiteral("Couldn't save: %1").arg(destination.errorString()));
            return;
        }
        destination.write(text.toUtf8());
        showToast(QStringLiteral("Settings saved to config.yaml"));
    });

    loadSettingsFields();
    layout->addStretch(1);
    return scrollPage(page);
}

void LemonydeWindow::loadSettingsFields() {
    if (!backendCombo_ || !hidpiCheck_ || !devicePreset_ || !themeCombo_) {
        return;
    }

    QFile file(state_.paths.settingsFile);
    const QString text = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();

    const QString backend = yamlGet(text, {QStringLiteral("graphics"), QStringLiteral("backend")});
    const int backendIndex = kBackends.indexOf(backend);
    backendCombo_->setCurrentIndex(backendIndex >= 0 ? backendIndex : 0);

    hidpiCheck_->setChecked(
        yamlGet(text, {QStringLiteral("window"), QStringLiteral("high_dpi")})
            .compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);

    devicePreset_->setText(yamlGet(text, {QStringLiteral("device")}));

    const QString theme = yamlGet(text, {QStringLiteral("appearance"), QStringLiteral("theme")});
    const int themeIndex = kThemes.indexOf(theme);
    themeCombo_->setCurrentIndex(themeIndex >= 0 ? themeIndex : 0);
}

}  // namespace lemonyde
