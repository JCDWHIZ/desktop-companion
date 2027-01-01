#include "app/WelcomeDialog.h"

#include "app/AboutDialog.h"
#include "app/CompanionController.h"
#include "platform/AutoStart.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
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
    auto* page = new QVBoxLayout(this);
    page->setSpacing(12);

    auto* text = new QLabel(tr(
        "<h3>Meet your desktop companion</h3>"
        "<p>He lives at the bottom of your screen. He reads, relaxes, keeps you company while you type, "
        "and goes to bed when you are away.</p>"
        "<ul>"
        "<li><b>Move him:</b> drag him up and let go.</li>"
        "<li><b>Everything else:</b> right-click his face next to the clock. "
        "It may be behind the small arrow there.</li>"
        "<li><b>Need calm?</b> Choose <i>Quiet mode</i> or <i>Pause companion</i> in that menu.</li>"
        "</ul>"
        "<p><b>Private by design:</b> he never sees which keys you press, what is on your screen or what a "
        "notification says. Nothing leaves this computer unless you turn on the optional assistant.</p>"));
    text->setWordWrap(true);
    page->addWidget(text);

    auto* form = new QFormLayout;
    auto* size = new QComboBox;
    size->addItems({tr("Tiny"), tr("Small"), tr("Medium"), tr("Large")});
    size->setCurrentIndex(static_cast<int>(controller->preferences().size));
    connect(size, &QComboBox::currentIndexChanged, controller, [controller](int index) {
        auto preferences = controller->preferences();
        preferences.size = static_cast<Preferences::Size>(index);
        controller->setPreferences(preferences);
    });
    form->addRow(tr("Si&ze"), size);
    page->addLayout(form);

    if (AutoStart::isAvailable()) {
        auto* autoStart = new QCheckBox(tr("&Start him when I sign in to Windows"));
        autoStart->setChecked(AutoStart().isEnabled());
        connect(autoStart, &QCheckBox::clicked, this, [autoStart](bool enabled) {
            AutoStart().setEnabled(enabled);
            autoStart->setChecked(AutoStart().isEnabled());
        });
        page->addWidget(autoStart);
    }

    auto* buttons = new QDialogButtonBox;
    auto* privacy = buttons->addButton(tr("&Privacy details"), QDialogButtonBox::ActionRole);
    connect(privacy, &QPushButton::clicked, this, [this] { AboutDialog(this).exec(); });
    auto* done = buttons->addButton(tr("&Hello!"), QDialogButtonBox::AcceptRole);
    done->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, [this, controller] {
        controller->request(BehaviorEngine::Command::Wave, QStringLiteral("wave"));
        accept();
    });
    page->addWidget(buttons);

    // Wrapped text makes the height depend on the width.
    setFixedWidth(420);
    setMinimumHeight(page->totalHeightForWidth(420));
    resize(420, minimumHeight());
}
