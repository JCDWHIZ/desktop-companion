#include "app/SettingsDialog.h"

#include "app/AssistantController.h"
#include "app/CompanionController.h"
#include "app/Theme.h"
#include "platform/AutoStart.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
QLabel* note(const QString& text)
{
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    Theme::setRole(label, "muted");
    return label;
}
} // namespace

SettingsDialog::SettingsDialog(CompanionController* controller, AssistantController* assistant, QWidget* parent)
    : QDialog(parent), controller_(controller), assistant_(assistant)
{
    setWindowTitle(tr("Desktop Companion settings"));
    Theme::styleWindow(this);

    auto* page = new QVBoxLayout(this);
    page->setContentsMargins(16, 16, 16, 14);
    page->setSpacing(12);

    page->addWidget(Theme::makeHeader(tr("Desktop Companion"), tr("Behaviour, reactions, and privacy controls")));

    QVBoxLayout* companionLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Companion"), &companionLayout));
    auto* form = new QFormLayout;
    form->setSpacing(10);
    size_ = new QComboBox;
    size_->addItems({tr("Tiny"), tr("Small"), tr("Medium"), tr("Large")});
    form->addRow(tr("Si&ze"), size_);
    sleepAfter_ = new QComboBox;
    for (const int minutes : {5, 10, 20, 30, 60}) sleepAfter_->addItem(tr("%1 minutes away").arg(minutes), minutes);
    sleepAfter_->addItem(tr("Never"), 0);
    form->addRow(tr("Goes to &bed after"), sleepAfter_);
    companionLayout->addLayout(form);
    quiet_ = new QCheckBox(tr("&Quiet mode: just stand there. Only a low battery still shows"));
    companionLayout->addWidget(quiet_);
    autoStart_ = new QCheckBox(tr("&Start him when I sign in to Windows"));
    companionLayout->addWidget(autoStart_);
    if (!AutoStart::isAvailable()) {
        autoStart_->setEnabled(false);
        companionLayout->addWidget(note(tr("Only the installed version can start with Windows.")));
    }

    QVBoxLayout* reactionsLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Reacts to"), &reactionsLayout));
    typing_ = new QCheckBox(tr("&Typing: gets out his own laptop, looks over and cheers you on"));
    reactionsLayout->addWidget(typing_);
    reactionsLayout->addWidget(note(tr("Guessed from the time of the last input. He sees where you write, never what.")));
    notifications_ = new QCheckBox(tr("&Notifications: looks at them and hops out of their way"));
    reactionsLayout->addWidget(notifications_);
    reactionsLayout->addWidget(note(tr("Only notices where a banner is showing, never what it says.")));
    power_ = new QCheckBox(tr("&Battery: charger connected and battery low"));
    reactionsLayout->addWidget(power_);

    QVBoxLayout* privacyLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Privacy"), &privacyLayout));
    privacyLevel_ = new QLabel;
    privacyLevel_->setWordWrap(true);
    Theme::setRole(privacyLevel_, "ok");
    privacyLayout->addWidget(privacyLevel_);
    appAwareness_ = new QCheckBox(tr("Notice what &kind of app is in front"));
    privacyLayout->addWidget(appAwareness_);
    privacyLayout->addWidget(note(tr("Uses the program's file name to tell work, video and calls apart. "
                                     "The name is neither stored nor sent. Password managers and banking apps are always ignored.")));
    privacyLayout->addWidget(note(tr("Also ignore these programs, one per line:")));
    deniedApps_ = new QPlainTextEdit;
    deniedApps_->setPlaceholderText(QStringLiteral("example.exe"));
    deniedApps_->setMaximumHeight(68);
    privacyLayout->addWidget(deniedApps_);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    auto* assistantButton = new QPushButton(tr("&Assistant..."));
    Theme::setAccent(assistantButton, "primary");
    footer->addWidget(assistantButton);
    footer->addStretch();
    auto* closeButton = new QPushButton(tr("Close"));
    Theme::setAccent(closeButton, "ghost");
    footer->addWidget(closeButton);
    page->addLayout(footer);

    connect(assistantButton, &QPushButton::clicked, assistant_, &AssistantController::openSettings);
    connect(assistant_, &AssistantController::settingsChanged, this, [this] { showPreferences(); });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    showPreferences();
    setMinimumWidth(460);
    resize(470, sizeHint().height());

    for (auto* box : {size_, sleepAfter_})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { applyChanges(); });
    for (auto* box : {quiet_, typing_, notifications_, power_, appAwareness_})
        connect(box, &QCheckBox::toggled, this, [this] { applyChanges(); });
    connect(autoStart_, &QCheckBox::clicked, this, [this](bool enabled) {
        AutoStart().setEnabled(enabled);
        refresh();
    });
    connect(deniedApps_, &QPlainTextEdit::textChanged, this, [this] { applyChanges(); });
    connect(controller_, &CompanionController::preferencesChanged, this, [this] { showPreferences(); });
}

void SettingsDialog::refresh()
{
    autoStart_->setChecked(AutoStart::isAvailable() && AutoStart().isEnabled());
}

void SettingsDialog::showPreferences()
{
    refresh();
    const auto& p = controller_->preferences();
    showing_ = true;
    size_->setCurrentIndex(static_cast<int>(p.size));
    if (sleepAfter_->findData(p.sleepAfterMinutes) < 0)
        sleepAfter_->addItem(tr("%1 minutes away").arg(p.sleepAfterMinutes), p.sleepAfterMinutes);
    sleepAfter_->setCurrentIndex(sleepAfter_->findData(p.sleepAfterMinutes));
    quiet_->setChecked(p.quiet);
    typing_->setChecked(p.reactToTyping);
    notifications_->setChecked(p.reactToNotifications);
    power_->setChecked(p.reactToPower);
    appAwareness_->setChecked(p.appAwareness);
    deniedApps_->setEnabled(p.appAwareness);
    // Not while the user is typing in it.
    if (!deniedApps_->hasFocus()) deniedApps_->setPlainText(p.deniedApps.join(QLatin1Char('\n')));
    const auto assistantPart = assistant_->settings().privacyLevel() == 0 ? QString()
        : tr("<br><b>Assistant is on:</b> what you send in the chat goes to the answering model.");
    privacyLevel_->setText((p.privacyLevel() == 0
        ? tr("<b>Active: level 0, ambient only.</b> Time, time since the last input, pointer and text cursor position, battery, screen state, full-screen apps, and where a notification is showing.")
        : tr("<b>Active: level 1, app awareness.</b> Level 0 plus the kind of app in front.")) + assistantPart);
    showing_ = false;
}

void SettingsDialog::applyChanges()
{
    if (showing_) return;
    Preferences p = controller_->preferences();
    p.size = static_cast<Preferences::Size>(size_->currentIndex());
    p.sleepAfterMinutes = sleepAfter_->currentData().toInt();
    p.quiet = quiet_->isChecked();
    p.reactToTyping = typing_->isChecked();
    p.reactToNotifications = notifications_->isChecked();
    p.reactToPower = power_->isChecked();
    p.appAwareness = appAwareness_->isChecked();
    p.deniedApps.clear();
    for (const auto& line : deniedApps_->toPlainText().split(QLatin1Char('\n'))) {
        if (const auto name = line.trimmed(); !name.isEmpty()) p.deniedApps << name;
    }
    controller_->setPreferences(p);
}
