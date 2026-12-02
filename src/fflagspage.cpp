#include "mainwindow.h"

#include "ui.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace lemonyde {

QWidget* LemonydeWindow::buildFflagsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);

    layout->addWidget(new HeadingLabel(QStringLiteral("FastFlags"), 24, page));

    auto* banner = new QLabel(
        QStringLiteral("Mocktail merges fflags.json into Roblox's client settings on launch. "
                       "Only allowlisted flags take effect — unlisted flags are silently ignored "
                       "by Roblox."),
        page);
    banner->setObjectName(QStringLiteral("warning"));
    banner->setWordWrap(true);
    layout->addWidget(banner);

    layout->addWidget(new HeadingLabel(QStringLiteral("Presets"), 18, page));
    auto* presetCard = makeCard(page);
    auto* presetLayout = new QVBoxLayout(presetCard);
    presetLayout->setContentsMargins(16, 14, 16, 14);
    presetLayout->setSpacing(10);
    presetLayout->addWidget(makeMutedLabel(
        QStringLiteral("Apply a known-good starting point, then fine-tune the active list below."),
        presetCard));

    auto* presetGrid = new QGridLayout();
    presetGrid->setHorizontalSpacing(8);
    presetGrid->setVerticalSpacing(8);
    const QVector<Preset> presets = builtInPresets();
    for (int i = 0; i < presets.size(); ++i) {
        const Preset preset = presets.at(i);
        auto* button = makeButton(preset.name, false, presetCard);
        connect(button, &QPushButton::clicked, this, [this, preset] {
            for (auto it = preset.values.constBegin(); it != preset.values.constEnd(); ++it) {
                state_.fflags.insert(it.key(), it.value());
            }
            refreshFflagsTable();
            showToast(QStringLiteral("Applied preset: %1 (remember to save)").arg(preset.name));
        });
        presetGrid->addWidget(button, i / 3, i % 3);
    }
    presetLayout->addLayout(presetGrid);
    layout->addWidget(presetCard);

    layout->addWidget(new HeadingLabel(QStringLiteral("Known FastFlags"), 18, page));
    auto* libraryCard = makeCard(page);
    auto* libraryLayout = new QVBoxLayout(libraryCard);
    libraryLayout->setContentsMargins(16, 14, 16, 14);
    libraryLayout->setSpacing(10);
    libraryLayout->addWidget(makeMutedLabel(
        QStringLiteral("Tap to add a confirmed allowlisted flag with a sensible default."),
        libraryCard));

    auto* libraryGrid = new QGridLayout();
    libraryGrid->setHorizontalSpacing(8);
    libraryGrid->setVerticalSpacing(8);
    const QVector<KnownFlag> flags = knownFlags();
    for (int i = 0; i < flags.size(); ++i) {
        const KnownFlag flag = flags.at(i);
        const QString name = QString::fromLatin1(flag.name);
        auto* button = makeButton(name, false, libraryCard);
        button->setToolTip(QString::fromLatin1(flag.tip));
        connect(button, &QPushButton::clicked, this, [this, name, flag] {
            if (state_.fflags.contains(name)) {
                showToast(QStringLiteral("%1 is already active").arg(name));
                return;
            }
            state_.fflags.insert(name, coerceValue(QString::fromLatin1(flag.defaultValue)));
            refreshFflagsTable();
            showToast(QStringLiteral("Added %1 (remember to save)").arg(name));
        });
        libraryGrid->addWidget(button, i / 2, i % 2);
    }
    libraryLayout->addLayout(libraryGrid);
    layout->addWidget(libraryCard);

    auto* activeHeader = new QHBoxLayout();
    activeHeader->setSpacing(8);
    activeHeader->addWidget(new HeadingLabel(QStringLiteral("Active FastFlags"), 18, page), 1);
    auto* addButton = makeIconButton(Icon::Add,
                                     QStringLiteral("Add custom flag"),
                                     page);
    activeHeader->addWidget(addButton, 0, Qt::AlignRight);
    layout->addLayout(activeHeader);

    fflagsTable_ = new QTableWidget(0, 3, page);
    fflagsTable_->setHorizontalHeaderLabels({QStringLiteral("Flag"), QStringLiteral("Value"), QString()});
    fflagsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    fflagsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    fflagsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    fflagsTable_->horizontalHeader()->resizeSection(2, 42);
    fflagsTable_->verticalHeader()->setVisible(false);
    fflagsTable_->verticalHeader()->setDefaultSectionSize(34);
    fflagsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    fflagsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    fflagsTable_->setEditTriggers(QAbstractItemView::DoubleClicked |
                                  QAbstractItemView::SelectedClicked |
                                  QAbstractItemView::EditKeyPressed);
    fflagsTable_->setAlternatingRowColors(true);
    fflagsTable_->setMinimumHeight(220);
    layout->addWidget(fflagsTable_);

    connect(fflagsTable_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (updatingFflagsTable_ || !item || item->column() != 1) {
            return;
        }
        QTableWidgetItem* nameItem = fflagsTable_->item(item->row(), 0);
        if (!nameItem) {
            return;
        }
        const QString name = nameItem->text();
        state_.fflags.insert(name, coerceValue(item->text()));
        showToast(QStringLiteral("%1 updated (remember to save)").arg(name));
    });

    connect(addButton, &QPushButton::clicked, this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("Add Custom FastFlag"));
        auto* dialogLayout = new QVBoxLayout(&dialog);
        dialogLayout->addWidget(makeMutedLabel(
            QStringLiteral("Flag names are case-sensitive."), &dialog));

        auto* form = new QFormLayout();
        auto* nameEdit = new QLineEdit(&dialog);
        nameEdit->setPlaceholderText(QStringLiteral("e.g. DFIntTextureQualityOverride"));
        auto* valueEdit = new QLineEdit(&dialog);
        valueEdit->setPlaceholderText(QStringLiteral("true / 2 / text"));
        form->addRow(QStringLiteral("Name"), nameEdit);
        form->addRow(QStringLiteral("Value"), valueEdit);
        dialogLayout->addLayout(form);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        dialogLayout->addWidget(buttons);

        if (dialog.exec() == QDialog::Accepted) {
            const QString name = nameEdit->text().trimmed();
            if (name.isEmpty()) {
                return;
            }
            const QString value = valueEdit->text().trimmed();
            state_.fflags.insert(name, value.isEmpty() ? QJsonValue(true) : coerceValue(value));
            refreshFflagsTable();
        }
    });

    auto* saveBar = new QHBoxLayout();
    saveBar->addStretch(1);
    auto* clearButton = makeButton(QStringLiteral("Clear All"), false, page);
    clearButton->setProperty("danger", true);
    auto* saveButton = makeButton(QStringLiteral("Save to fflags.json"), true, page);
    saveBar->addWidget(clearButton);
    saveBar->addWidget(saveButton);
    layout->addLayout(saveBar);

    connect(clearButton, &QPushButton::clicked, this, [this] {
        confirm(QStringLiteral("Clear all FastFlags?"),
                QStringLiteral("This empties the in-memory list. Nothing is written to disk "
                               "until you press Save."),
                QStringLiteral("Clear"), [this] {
                    state_.fflags = QJsonObject();
                    refreshFflagsTable();
                });
    });

    connect(saveButton, &QPushButton::clicked, this, [this] {
        QString error;
        if (saveFflags(state_.paths, state_.fflags, &error)) {
            showToast(QStringLiteral("Saved to fflags.json"));
        } else {
            showToast(QStringLiteral("Couldn't save: %1").arg(error));
        }
    });

    refreshFflagsTable();
    layout->addStretch(1);
    return scrollPage(page);
}

void LemonydeWindow::refreshFflagsTable() {
    if (!fflagsTable_) {
        return;
    }

    updatingFflagsTable_ = true;
    fflagsTable_->setRowCount(0);

    QStringList names = state_.fflags.keys();
    names.sort();
    fflagsTable_->setRowCount(names.size());

    for (int row = 0; row < names.size(); ++row) {
        const QString name = names.at(row);
        auto* nameItem = new QTableWidgetItem(name);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        auto* valueItem = new QTableWidgetItem(valueToString(state_.fflags.value(name)));
        fflagsTable_->setItem(row, 0, nameItem);
        fflagsTable_->setItem(row, 1, valueItem);

        auto* deleteButton = makeIconButton(Icon::Trash,
                                            QStringLiteral("Remove"),
                                            fflagsTable_);
        connect(deleteButton, &QPushButton::clicked, this, [this, name] {
            state_.fflags.remove(name);
            refreshFflagsTable();
        });
        fflagsTable_->setCellWidget(row, 2, deleteButton);
    }

    updatingFflagsTable_ = false;
}

}  // namespace lemonyde
