// Small shared Qt widgets and helpers used by every page.

#pragma once

#include <QColor>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QWidget>

class QFrame;
class QPushButton;

namespace lemonyde {

// Browsers and action buttons use a small, hand-drawn monochrome icon set so
// the UI doesn't depend on whichever icon theme happens to be installed.
enum class Icon {
    Home,
    FFlags,
    Textures,
    Settings,
    Advanced,
    About,
    Refresh,
    Folder,
    Add,
    Trash,
    Check,
    Info,
};

// A plain, solid-colour section heading.
class HeadingLabel : public QLabel {
public:
    explicit HeadingLabel(QString text, int pixelSize = 18, QWidget* parent = nullptr);
};

QString loadStyleSheet();
QIcon appIcon();
QPixmap svgPixmap(const QString& resource, int size);
QPixmap iconPixmap(Icon icon, int size, const QColor& color = QColor(201, 201, 210));
QIcon simpleIcon(Icon icon);

QFrame* makeCard(QWidget* parent = nullptr);
QLabel* makeMutedLabel(const QString& text, QWidget* parent = nullptr);
QPushButton* makeButton(const QString& text, bool primary = false, QWidget* parent = nullptr);
QPushButton* makeIconButton(Icon icon, const QString& tooltip, QWidget* parent = nullptr);

}  // namespace lemonyde
