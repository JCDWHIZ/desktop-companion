#include "app/WelcomeDialog.h"

#include "app/AboutDialog.h"
#include "app/CompanionController.h"
#include "app/Theme.h"
#include "platform/AutoStart.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace {
const auto shownKey = QStringLiteral("onboarding/shown");
}

bool WelcomeDialog::wasShown() { return QSettings().value(shownKey, false).toBool(); }
void WelcomeDialog::markShown() { QSettings().setValue(shownKey, true); }

WelcomeDialog::WelcomeDialog(CompanionController* controller, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Welcome"));
    Theme::styleWindow(this);

    auto* page = new QVBoxLayout(this);
    page->setContentsMargins(18, 18, 18, 16);
    page->setSpacing(12);

    page->addWidget(Theme::makeHeader(
        tr("Meet your desktop companion"),
        tr("Private by design · lives at the bottom of your screen")));

    QVBoxLayout* introLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Quick guide"), &introLayout));
    auto* text = new QLabel(tr(
        "<p style='margin:0 0 8px 0;'>He reads, relaxes, keeps you company while you type, "
        "and goes to bed when you are away.</p>"
        "<ul style='margin:0; padding-left:18px;'>"
        "<li style='margin-bottom:4px;'><b>Move him:</b> drag him up and let go.</li>"
        "<li style='margin-bottom:4px;'><b>Everything else:</b> right-click his face next to the clock "
        "(it may be behind the small arrow).</li>"
        "<li><b>Need calm?</b> Choose <i>Quiet mode</i> or <i>Pause companion</i> in that menu.</li>"
        "</ul>"));
    text->setWordWrap(true);
    introLayout->addWidget(text);

    auto* privacyNote = new QLabel(tr(
        "He never sees which keys you press, what is on your screen, or what a notification says. "
        "Nothing leaves this computer unless you turn on the optional assistant."));
    privacyNote->setWordWrap(true);
    Theme::setRole(privacyNote, "ok");
    page->addWidget(privacyNote);

    QVBoxLayout* setupLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Quick setup"), &setupLayout));
    auto* form = new QFormLayout;
    form->setSpacing(10);
    auto* size = new QComboBox;
    size->addItems({tr("Tiny"), tr("Small"), tr("Medium"), tr("Large")});
    size->setCurrentIndex(static_cast<int>(controller->preferences().size));
    connect(size, &QComboBox::currentIndexChanged, controller, [controller](int index) {
        auto preferences = controller->preferences();
        preferences.size = static_cast<Preferences::Size>(index);
        controller->setPreferences(preferences);
    });
    form->addRow(tr("Si&ze"), size);
    setupLayout->addLayout(form);

    if (AutoStart::isAvailable()) {
        auto* autoStart = new QCheckBox(tr("&Start him when I sign in to Windows"));
        autoStart->setChecked(AutoStart().isEnabled());
        connect(autoStart, &QCheckBox::clicked, this, [autoStart](bool enabled) {
            AutoStart().setEnabled(enabled);
            autoStart->setChecked(AutoStart().isEnabled());
        });
        setupLayout->addWidget(autoStart);
    }

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    auto* privacy = new QPushButton(tr("&Privacy details"));
    Theme::setAccent(privacy, "ghost");
    connect(privacy, &QPushButton::clicked, this, [this] { AboutDialog(this).exec(); });
    footer->addWidget(privacy);
    footer->addStretch();
    auto* done = new QPushButton(tr("&Say hello"));
    done->setDefault(true);
    Theme::setAccent(done, "primary");
    connect(done, &QPushButton::clicked, this, [this, controller] {
        controller->request(BehaviorEngine::Command::Wave, QStringLiteral("wave"));
        accept();
    });
    footer->addWidget(done);
    page->addLayout(footer);

    setFixedWidth(450);
    adjustSize();
}
