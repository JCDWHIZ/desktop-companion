#include "app/AboutDialog.h"

#include "app/Theme.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

namespace {
const auto projectPage = QStringLiteral("https://github.com/JCDWHIZ/Desktop-companion");
}

void openReleasesPage() { QDesktopServices::openUrl(QUrl(projectPage + QStringLiteral("/releases"))); }

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("About Desktop Companion"));
    Theme::styleWindow(this);

    auto* page = new QVBoxLayout(this);
    page->setContentsMargins(16, 16, 16, 14);
    page->setSpacing(12);

    auto* versionPill = new QLabel(tr("v%1").arg(QApplication::applicationVersion()));
    Theme::setRole(versionPill, "pill");
    page->addWidget(Theme::makeHeader(
        tr("Desktop Companion"),
        tr("GPL-3.0 open source · Qt %1 (LGPL-3.0)").arg(QString::fromLatin1(qVersion())),
        versionPill));

    auto* links = new QLabel(tr(
        "Free software that comes with no warranty. "
        "<a href=\"%1\">View source code on GitHub</a> · Licence texts are in the installation folder.")
        .arg(projectPage));
    links->setWordWrap(true);
    links->setOpenExternalLinks(true);
    Theme::setRole(links, "muted");
    page->addWidget(links);

    auto* privacy = new QTextBrowser;
    privacy->setObjectName(QStringLiteral("privacyBrowser"));
    privacy->setOpenExternalLinks(true);
    if (QFile text(QStringLiteral(":/docs/PRIVACY.md")); text.open(QIODevice::ReadOnly))
        privacy->setMarkdown(QString::fromUtf8(text.readAll()));
    page->addWidget(privacy, 1);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    auto* updates = new QPushButton(tr("Check for &updates"));
    updates->setToolTip(tr("Opens the download page in your browser"));
    Theme::setAccent(updates, "primary");
    connect(updates, &QPushButton::clicked, this, [] { openReleasesPage(); });
    footer->addWidget(updates);
    footer->addStretch();
    auto* closeButton = new QPushButton(tr("Close"));
    Theme::setAccent(closeButton, "ghost");
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(closeButton);
    page->addLayout(footer);

    setMinimumSize(460, 480);
    resize(560, 600);
}
