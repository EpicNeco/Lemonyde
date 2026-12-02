#include "mainwindow.h"

#include "ui.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace lemonyde {

QWidget* LemonydeWindow::buildAboutPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(16);
    layout->setAlignment(Qt::AlignTop);

    auto* logo = new QLabel(page);
    logo->setPixmap(svgPixmap(QStringLiteral(":/lemonyde.svg"), 104));
    logo->setFixedSize(104, 104);
    logo->setScaledContents(true);
    layout->addWidget(logo, 0, Qt::AlignHCenter);
    layout->addWidget(new HeadingLabel(QStringLiteral("Lemonyde"), 28, page), 0, Qt::AlignHCenter);

    auto* version = makeMutedLabel(
        QStringLiteral("version %1 (Qt 6) · unofficial community bootstrapper")
            .arg(QString::fromLatin1(kVersion)),
        page);
    version->setAlignment(Qt::AlignCenter);
    layout->addWidget(version);

    layout->addWidget(new HeadingLabel(QStringLiteral("Links"), 18, page));
    auto* linksCard = makeCard(page);
    auto* linksLayout = new QVBoxLayout(linksCard);
    linksLayout->setContentsMargins(18, 14, 18, 14);
    linksLayout->setSpacing(12);

    struct Link {
        const char* label;
        const char* url;
    };
    const Link links[] = {
        {"Mocktail website", "https://mocktail.bigrat.space/"},
        {"Mocktail on Flathub", "https://flathub.org/apps/space.bigrat.mocktail"},
        {"Mocktail source / issue tracker", "https://github.com/komaruworld/mocktail"},
        {"FastFlags allowlist reference (Sober guide)", "https://github.com/dyokism/sober-fastflags"},
    };

    for (const Link& link : links) {
        auto* label = new QLabel(
            QStringLiteral("<a href=\"%1\" style=\"color:#ffd400; text-decoration:none;\">%2</a>"
                           "<br><span style=\"color:#8f8f98;\">%3</span>")
                .arg(QString::fromLatin1(link.url),
                     QString::fromLatin1(link.label),
                     QString::fromLatin1(link.url)),
            linksCard);
        label->setTextFormat(Qt::RichText);
        label->setOpenExternalLinks(true);
        label->setWordWrap(true);
        linksLayout->addWidget(label);
    }
    layout->addWidget(linksCard);

    auto* disclaimer = makeMutedLabel(
        QStringLiteral("Lemonyde is an independent, unofficial tool and is not affiliated with, "
                       "endorsed by, or supported by Roblox Corporation or the Mocktail project "
                       "authors. FFlag allowlists are controlled by Roblox and may change at any "
                       "time; flags outside the allowlist are ignored automatically."),
        page);
    disclaimer->setAlignment(Qt::AlignCenter);
    layout->addWidget(disclaimer);

    layout->addStretch(1);
    return scrollPage(page);
}

}  // namespace lemonyde
