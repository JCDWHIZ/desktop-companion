#include "app/AboutDialog.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFile>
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
    auto* page = new QVBoxLayout(this);

    auto* about = new QLabel(tr(
        "<h3>Desktop Companion %1</h3>"
        "<p>Free software under the GNU General Public License, version 3. It comes with no warranty. "
        "<a href=\"%2\">Source code</a></p>"
        "<p>Uses Qt %3 under the GNU Lesser General Public License, version 3. "
        "The licence texts are in the folder he is installed in.</p>")
        .arg(QApplication::applicationVersion(), projectPage, QString::fromLatin1(qVersion())));
    about->setWordWrap(true);
    about->setOpenExternalLinks(true);
    page->addWidget(about);

    auto* privacy = new QTextBrowser;
    privacy->setOpenExternalLinks(true);
    if (QFile text(QStringLiteral(":/docs/PRIVACY.md")); text.open(QIODevice::ReadOnly))
        privacy->setMarkdown(QString::fromUtf8(text.readAll()));
    page->addWidget(privacy, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* updates = buttons->addButton(tr("Check for &updates"), QDialogButtonBox::ActionRole);
    updates->setToolTip(tr("Opens the download page in your browser"));
    connect(updates, &QPushButton::clicked, this, [] { openReleasesPage(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    page->addWidget(buttons);
    resize(520, 560);
}
