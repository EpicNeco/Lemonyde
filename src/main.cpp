#include "mainwindow.h"
#include "ui.h"

#include <QApplication>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Lemonyde"));
    QApplication::setApplicationDisplayName(QStringLiteral("Lemonyde"));
    QApplication::setApplicationVersion(QString::fromLatin1(lemonyde::kVersion));
    QApplication::setOrganizationName(QStringLiteral("EpicNeco"));
    QApplication::setDesktopFileName(QStringLiteral("lemonyde"));
    QApplication::setWindowIcon(lemonyde::appIcon());

    lemonyde::LemonydeWindow window;
    window.show();

    return app.exec();
}
