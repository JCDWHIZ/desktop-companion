#include "app/TrayController.h"

#include "app/AboutDialog.h"
#include "app/AssistantController.h"
#include "app/CompanionController.h"
#include "app/SettingsDialog.h"
#include "app/WelcomeDialog.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QIcon>
#include <QPainter>
#include <QPen>
#include <QPixmap>

namespace {
QIcon createTrayIcon()
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor("#132943"));
    painter.setPen(QPen(QColor("#5af2ff"), 2));
    painter.drawRoundedRect(4, 6, 24, 20, 8, 8);
    painter.setBrush(QColor("#5af2ff"));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(10, 14, 4, 4);
    painter.drawEllipse(18, 14, 4, 4);

    return QIcon(pixmap);
}
} // namespace

TrayController::TrayController(CompanionController* companionController,
                               AssistantController* assistantController, QObject* parent)
    : QObject(parent), companion_(companionController), assistant_(assistantController), menu_(), trayIcon_(createTrayIcon(), this)
{
    using Command = BehaviorEngine::Command;
    connect(menu_.addAction(tr("Talk to him...")), &QAction::triggered, assistantController,
            [assistantController] { assistantController->openChat(); });
    auto* activities = menu_.addMenu(tr("Do something"));
    const auto activity = [&](const QString& text, Command command, const QString& name) {
        connect(activities->addAction(text), &QAction::triggered, companionController,
                [companionController, command, name] { companionController->request(command, name); });
    };
    activity(tr("Wave"), Command::Wave, QStringLiteral("wave"));
    activity(tr("Read a book"), Command::Read, QStringLiteral("read"));
    activity(tr("Relax"), Command::Relax, QStringLiteral("relax"));
    activity(tr("Check the time"), Command::CheckWatch, QStringLiteral("watch"));
    activities->addSeparator();
    activity(tr("Go to bed"), Command::Sleep, QStringLiteral("sleep"));
    activity(tr("Wake up"), Command::Wake, QStringLiteral("wake"));
    activity(tr("Morning routine"), Command::MorningRoutine, QStringLiteral("morning"));

    auto* sizes = menu_.addMenu(tr("Size"));
    auto* sizeGroup = new QActionGroup(sizes);
    const QStringList sizeNames{tr("Tiny"), tr("Small"), tr("Medium"), tr("Large")};
    for (int i = 0; i < sizeNames.size(); ++i) {
        auto* action = sizeGroup->addAction(sizes->addAction(sizeNames[i]));
        action->setCheckable(true);
        connect(action, &QAction::triggered, companionController, [companionController, i] {
            auto preferences = companionController->preferences();
            preferences.size = static_cast<Preferences::Size>(i);
            companionController->setPreferences(preferences);
        });
    }

    auto* quietAction = menu_.addAction(tr("Quiet mode"));
    quietAction->setCheckable(true);
    connect(quietAction, &QAction::triggered, companionController, [companionController](bool quiet) {
        auto preferences = companionController->preferences();
        preferences.quiet = quiet;
        companionController->setPreferences(preferences);
    });
    const auto showPreferences = [this, companionController, sizeGroup, quietAction] {
        const auto& preferences = companionController->preferences();
        sizeGroup->actions().at(static_cast<int>(preferences.size))->setChecked(true);
        quietAction->setChecked(preferences.quiet);
        const QStringList levels{tr("ambient only"), tr("app awareness"), tr("assistant"), tr("assistant that may open things")};
        const int level = assistant_->privacyLevel();
        trayIcon_.setToolTip(tr("Desktop Companion\nPrivacy level %1: %2").arg(level).arg(levels.at(level)));
    };
    showPreferences();
    connect(companionController, &CompanionController::preferencesChanged, this, showPreferences);
    connect(assistantController, &AssistantController::settingsChanged, this, showPreferences);
    connect(menu_.addAction(tr("Settings...")), &QAction::triggered, this, [this] { openSettings(); });
    connect(menu_.addAction(tr("About and privacy...")), &QAction::triggered, this, [this] { openAbout(); });
    connect(menu_.addAction(tr("Check for updates (opens browser)")), &QAction::triggered, this,
            [] { openReleasesPage(); });
    menu_.addSeparator();

    auto* pauseAction = menu_.addAction(tr("Pause companion"));
    pauseAction->setCheckable(true);
    pauseAction->setChecked(companionController->isPaused());

    auto* clickThroughAction = menu_.addAction(tr("Click through"));
    clickThroughAction->setCheckable(true);
    clickThroughAction->setChecked(companionController->isClickThroughEnabled());
    menu_.addSeparator();

    auto* quitAction = menu_.addAction(tr("Quit"));

    connect(pauseAction, &QAction::toggled,
            companionController, &CompanionController::setPaused);
    connect(clickThroughAction, &QAction::toggled,
            companionController, &CompanionController::setClickThroughEnabled);
    connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);

    connect(companionController, &CompanionController::pausedChanged,
            pauseAction, [companionController, pauseAction] {
                pauseAction->setChecked(companionController->isPaused());
            });
    connect(companionController, &CompanionController::clickThroughEnabledChanged,
            clickThroughAction, [companionController, clickThroughAction] {
                clickThroughAction->setChecked(companionController->isClickThroughEnabled());
            });

    trayIcon_.setContextMenu(&menu_);
}

TrayController::~TrayController() = default;

namespace {
void present(QDialog& dialog)
{
    dialog.show();
    dialog.raise();
    dialog.activateWindow();
}
} // namespace

void TrayController::openSettings()
{
    if (!settings_) settings_ = std::make_unique<SettingsDialog>(companion_, assistant_);
    settings_->refresh();
    present(*settings_);
}

void TrayController::openWelcome()
{
    if (!welcome_) welcome_ = std::make_unique<WelcomeDialog>(companion_);
    WelcomeDialog::markShown();
    present(*welcome_);
}

void TrayController::openAbout()
{
    if (!about_) about_ = std::make_unique<AboutDialog>();
    present(*about_);
}

void TrayController::show()
{
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        trayIcon_.show();
    }
}
