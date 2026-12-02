#include "ui.h"

#include <QApplication>
#include <QFile>
#include <QFrame>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QPushButton>
#include <QSvgRenderer>

#include <cmath>

namespace lemonyde {

namespace {

constexpr qreal kPi = 3.14159265358979323846;

QPointF onCircle(const QPointF& center, qreal radius, qreal degrees) {
    const qreal radians = degrees * kPi / 180.0;
    return {center.x() + std::cos(radians) * radius,
            center.y() - std::sin(radians) * radius};
}

}  // namespace

HeadingLabel::HeadingLabel(QString text, int pixelSize, QWidget* parent)
    : QLabel(std::move(text), parent) {
    QFont heading = font();
    heading.setPixelSize(pixelSize);
    heading.setWeight(QFont::Bold);
    setFont(heading);
    setObjectName(QStringLiteral("heading"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

QString loadStyleSheet() {
    QFile file(QStringLiteral(":/style.qss"));
    if (file.open(QIODevice::ReadOnly)) {
        return QString::fromUtf8(file.readAll());
    }
    return QStringLiteral(
        "QMainWindow, QWidget { background:#19191d; color:#f2edda; }"
        "QListWidget#categories { background:#141417; border:none; }"
        "QFrame#card { background:#212126; border:1px solid #33333b; border-radius:10px; }");
}

QPixmap svgPixmap(const QString& resource, int size) {
    QSvgRenderer renderer(resource);
    if (!renderer.isValid()) {
        return {};
    }

    qreal ratio = 1.0;
    if (qApp) {
        ratio = qApp->devicePixelRatio();
    }
    if (ratio <= 0.0) {
        ratio = 1.0;
    }

    QImage image(QSize(size, size) * ratio, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(ratio);

    QPainter painter(&image);
    renderer.render(&painter, QRectF(0, 0, size, size));
    painter.end();

    return QPixmap::fromImage(image);
}

QPixmap iconPixmap(Icon icon, int size, const QColor& color) {
    if (size <= 0) {
        size = 20;
    }

    qreal ratio = 1.0;
    if (qApp) {
        ratio = qApp->devicePixelRatio();
    }
    if (ratio <= 0.0) {
        ratio = 1.0;
    }

    QPixmap pixmap(QSize(size, size) * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(size / 24.0, size / 24.0);

    painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);

    const QPointF center(12, 12);

    switch (icon) {
        case Icon::Home:
            painter.drawPolyline(QPolygonF{
                QPointF(3.5, 11), QPointF(12, 3.5), QPointF(20.5, 11)});
            painter.drawPolyline(QPolygonF{
                QPointF(5.5, 9.5), QPointF(5.5, 20.5), QPointF(10, 20.5),
                QPointF(10, 15), QPointF(14, 15), QPointF(14, 20.5),
                QPointF(18.5, 20.5), QPointF(18.5, 9.5)});
            break;

        case Icon::FFlags: {
            QPainterPath flag;
            flag.moveTo(7.5, 4.5);
            flag.lineTo(19, 7);
            flag.lineTo(7.5, 11);
            flag.closeSubpath();
            painter.drawPath(flag);
            painter.drawLine(QPointF(7.5, 3.5), QPointF(7.5, 20.5));
            break;
        }

        case Icon::Textures:
            painter.drawRoundedRect(QRectF(3.5, 4.5, 17, 15), 2, 2);
            painter.setBrush(color);
            painter.drawEllipse(QPointF(8.5, 9), 1.4, 1.4);
            painter.setBrush(Qt::NoBrush);
            painter.drawPolyline(QPolygonF{
                QPointF(5, 17), QPointF(9.5, 12), QPointF(13, 15.5),
                QPointF(16, 12.5), QPointF(19.5, 17)});
            break;

        case Icon::Settings:
            for (int i = 0; i < 6; ++i) {
                const qreal angle = i * 60.0;
                painter.drawLine(onCircle(center, 7.2, angle),
                                 onCircle(center, 9.2, angle));
            }
            painter.drawEllipse(center, 7.0, 7.0);
            painter.drawEllipse(center, 2.6, 2.6);
            break;

        case Icon::Advanced:
            painter.drawRoundedRect(QRectF(3, 4.5, 18, 15), 2, 2);
            painter.drawPolyline(QPolygonF{
                QPointF(7, 9), QPointF(10.5, 12), QPointF(7, 15)});
            painter.drawLine(QPointF(13, 15.5), QPointF(17.5, 15.5));
            break;

        case Icon::About:
            painter.drawEllipse(center, 8.5, 8.5);
            painter.drawLine(QPointF(12, 11), QPointF(12, 16.5));
            painter.setBrush(color);
            painter.drawEllipse(QPointF(12, 8), 1.1, 1.1);
            painter.setBrush(Qt::NoBrush);
            break;

        case Icon::Refresh: {
            const QRectF arc(4.5, 4.5, 15, 15);
            painter.drawArc(arc, 35 * 16, 290 * 16);
            const QPointF tip = onCircle(center, 7.5, 35);
            painter.setBrush(color);
            painter.drawPolygon(QPolygonF{
                tip,
                QPointF(tip.x() - 2.8, tip.y() + 0.1),
                QPointF(tip.x() - 0.2, tip.y() - 2.8)});
            painter.setBrush(Qt::NoBrush);
            break;
        }

        case Icon::Folder: {
            QPainterPath folder;
            folder.moveTo(3.5, 19.5);
            folder.lineTo(3.5, 5.5);
            folder.lineTo(9.5, 5.5);
            folder.lineTo(11.5, 8);
            folder.lineTo(20.5, 8);
            folder.lineTo(20.5, 19.5);
            folder.closeSubpath();
            painter.drawPath(folder);
            break;
        }

        case Icon::Add:
            painter.drawLine(QPointF(12, 5), QPointF(12, 19));
            painter.drawLine(QPointF(5, 12), QPointF(19, 12));
            break;

        case Icon::Trash:
            painter.drawLine(QPointF(4.5, 7), QPointF(19.5, 7));
            painter.drawPolyline(QPolygonF{
                QPointF(9.5, 7), QPointF(10, 4.5), QPointF(14, 4.5),
                QPointF(14.5, 7)});
            painter.drawPolyline(QPolygonF{
                QPointF(6.5, 7), QPointF(7.5, 20.5), QPointF(16.5, 20.5),
                QPointF(17.5, 7)});
            painter.drawLine(QPointF(10.5, 10.5), QPointF(11, 17.5));
            painter.drawLine(QPointF(13.5, 10.5), QPointF(13, 17.5));
            break;

        case Icon::Check:
            painter.drawPolyline(QPolygonF{
                QPointF(4.5, 12.5), QPointF(9.5, 17.5), QPointF(19.5, 6.5)});
            break;

        case Icon::Info:
            painter.drawEllipse(center, 8.5, 8.5);
            painter.drawLine(QPointF(12, 11), QPointF(12, 16.5));
            painter.setBrush(color);
            painter.drawEllipse(QPointF(12, 8), 1.1, 1.1);
            painter.setBrush(Qt::NoBrush);
            break;
    }

    painter.end();
    return pixmap;
}

QIcon simpleIcon(Icon icon) {
    QIcon result;
    result.addPixmap(iconPixmap(icon, 20, QColor(185, 185, 194)),
                     QIcon::Normal, QIcon::Off);
    result.addPixmap(iconPixmap(icon, 20, QColor(255, 228, 92)),
                     QIcon::Active, QIcon::Off);
    result.addPixmap(iconPixmap(icon, 20, QColor(255, 228, 92)),
                     QIcon::Selected, QIcon::Off);
    result.addPixmap(iconPixmap(icon, 20, QColor(109, 109, 118)),
                     QIcon::Disabled, QIcon::Off);
    return result;
}

QIcon appIcon() {
    const QPixmap pixmap = svgPixmap(QStringLiteral(":/lemonyde.svg"), 128);
    if (!pixmap.isNull()) {
        return QIcon(pixmap);
    }
    return QIcon::fromTheme(QStringLiteral("lemonyde"));
}

QFrame* makeCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("card"));
    card->setFrameShape(QFrame::NoFrame);
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return card;
}

QLabel* makeMutedLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("muted"));
    label->setWordWrap(true);
    return label;
}

QPushButton* makeButton(const QString& text, bool primary, QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setCursor(Qt::PointingHandCursor);
    button->setProperty("primary", primary);
    return button;
}

QPushButton* makeIconButton(Icon icon, const QString& tooltip, QWidget* parent) {
    auto* button = new QPushButton(parent);
    button->setIcon(simpleIcon(icon));
    button->setIconSize(QSize(16, 16));
    button->setToolTip(tooltip);
    button->setCursor(Qt::PointingHandCursor);
    button->setProperty("flat", true);
    button->setFixedSize(30, 30);
    return button;
}

}  // namespace lemonyde
