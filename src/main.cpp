#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

#include <memory>

#include "app/AssistantController.h"
#include "app/CompanionController.h"
#include "app/Theme.h"
#include "app/TrayController.h"
#include "app/WelcomeDialog.h"
#include "core/SessionRecovery.h"
#include "core/StructuredLogger.h"
#include "platform/SingleInstance.h"

int main(int argc, char* argv[])
{
    QApplication::setOrganizationName(QStringLiteral("JCDWHIZ"));
    QApplication::setApplicationName(QStringLiteral("DesktopCompanion"));
    QApplication::setApplicationVersion(QStringLiteral(DESKTOP_COMPANION_VERSION));

    QApplication application(argc, argv);
    Theme::install(application);
    // Closing the settings window must not end the companion.
    QApplication::setQuitOnLastWindowClosed(false);
    QQuickWindow::setDefaultAlphaBuffer(true);

    QCommandLineParser commandLine;
    commandLine.setApplicationDescription(
        QStringLiteral("Native Windows desktop companion"));
    commandLine.addHelpOption();
    commandLine.addOption({QStringLiteral("renderer"),
                           QStringLiteral("Renderer: 3d, 2d or placeholder."),
                           QStringLiteral("renderer"),
                           QStringLiteral("3d")});
    commandLine.addOption({QStringLiteral("benchmark-clip"),
                           QStringLiteral("Pin a semantic clip for a performance sample: "
                                          "any name in AnimationClip.h, such as idle, read or parachute."),
                           QStringLiteral("clip")});
    commandLine.addOption({QStringLiteral("settings"),
                           QStringLiteral("Open the settings window at start.")});
    commandLine.addOption({QStringLiteral("autostart"),
                           QStringLiteral("Started by Windows: never opens a window by itself.")});
    commandLine.addOption({QStringLiteral("quit"),
                           QStringLiteral("End the running companion and wait until it is gone.")});
    commandLine.process(application);

    const auto rendererArgument = commandLine.value(QStringLiteral("renderer")).toLower();
    QString rendererMode;
    if (rendererArgument == QStringLiteral("2d")) {
        rendererMode = QStringLiteral("twoDimensional");
    } else if (rendererArgument == QStringLiteral("placeholder")) {
        rendererMode = QStringLiteral("placeholder");
    } else if (rendererArgument == QStringLiteral("3d")) {
        rendererMode = QStringLiteral("threeDimensional");
    } else {
        qCritical("Unknown renderer. Use 3d, 2d, or placeholder.");
        return EXIT_FAILURE;
    }

    // Measurements may run next to the everyday companion.
    const auto benchmark = commandLine.isSet(QStringLiteral("benchmark-clip"));
    std::unique_ptr<SingleInstance> instance;
    if (!benchmark) {
        instance = std::make_unique<SingleInstance>();
        if (commandLine.isSet(QStringLiteral("quit"))) {
            if (!instance->isFirst()) instance->requestQuit();
            instance.reset();
            return SingleInstance::waitUntilGone(5000) ? EXIT_SUCCESS : EXIT_FAILURE;
        }
        if (!instance->isFirst()) {
            if (!commandLine.isSet(QStringLiteral("autostart"))) instance->requestSettings();
            return EXIT_SUCCESS;
        }
    }

    StructuredLogger logger;
    logger.installQtMessageHandler();
    SessionRecovery sessionRecovery(logger);
    const auto recoveredPreviousSession = sessionRecovery.start();
    logger.write(QStringLiteral("application_started"), {
        {QStringLiteral("recoveredPreviousSession"), recoveredPreviousSession},
    });

    CompanionController companionController;
    if (benchmark
        && !companionController.pinAnimationClipForBenchmark(
            commandLine.value(QStringLiteral("benchmark-clip")))) {
        logger.write(QStringLiteral("benchmark_clip_rejected"));
        qCritical("Unknown benchmark clip.");
        return EXIT_FAILURE;
    }
    AssistantController assistantController(&companionController);
    TrayController trayController(&companionController, &assistantController);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(
        QStringLiteral("companionController"), &companionController);
    engine.rootContext()->setContextProperty(
        QStringLiteral("rendererMode"), rendererMode);

    QObject::connect(&companionController, &CompanionController::stateChanged,
                     &application, [&logger, &companionController] {
                         logger.write(QStringLiteral("behavior_state_changed"), {
                             {QStringLiteral("state"), companionController.state()},
                         });
                     });
    QObject::connect(&companionController, &CompanionController::commandRequested,
                     &application, [&logger](const QString& command) {
                         logger.write(QStringLiteral("behavior_command_requested"), {
                             {QStringLiteral("command"), command},
                         });
                     });
    QObject::connect(&companionController, &CompanionController::pausedChanged,
                     &application, [&logger, &companionController] {
                         logger.write(QStringLiteral("user_pause_changed"), {
                             {QStringLiteral("paused"), companionController.isPaused()},
                         });
                     });
    QObject::connect(&companionController,
                     &CompanionController::clickThroughEnabledChanged,
                     &application, [&logger, &companionController] {
                         logger.write(QStringLiteral("click_through_changed"), {
                             {QStringLiteral("enabled"),
                              companionController.isClickThroughEnabled()},
                         });
                     });
    QObject::connect(&companionController, &CompanionController::systemSuspendedChanged,
                     &application, [&logger, &companionController] {
                         logger.write(QStringLiteral("display_availability_changed"), {
                             {QStringLiteral("available"),
                              !companionController.isSystemSuspended()},
                         });
                     });
    QObject::connect(&assistantController, &AssistantController::questionAsked,
                     &application, [&logger](const QString& provider) {
                         logger.write(QStringLiteral("assistant_question"), {{QStringLiteral("provider"), provider}});
                     });
    QObject::connect(&assistantController, &AssistantController::toolHandled,
                     &application, [&logger](const QString& tool, const QString& outcome) {
                         logger.write(QStringLiteral("assistant_tool"), {
                             {QStringLiteral("tool"), tool}, {QStringLiteral("outcome"), outcome},
                         });
                     });
    QObject::connect(&companionController, &CompanionController::windowPositionRecovered,
                     &application, [&logger] {
                         logger.write(QStringLiteral("window_position_recovered"));
                     });
    QObject::connect(&application, &QCoreApplication::aboutToQuit,
                     &application, [&sessionRecovery] {
                         sessionRecovery.markCleanShutdown();
                     });

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &application,
        [] { QCoreApplication::exit(EXIT_FAILURE); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("DesktopCompanion"), QStringLiteral("Main"));
    if (instance) {
        trayController.show();
        QObject::connect(instance.get(), &SingleInstance::settingsRequested,
                         &application, [&trayController] { trayController.openSettings(); });
        QObject::connect(instance.get(), &SingleInstance::quitRequested,
                         &application, &QCoreApplication::quit);
    }
    if (commandLine.isSet(QStringLiteral("settings"))) {
        trayController.openSettings();
    } else if (instance && !commandLine.isSet(QStringLiteral("autostart"))
               && !WelcomeDialog::wasShown()) {
        trayController.openWelcome();
    }
    const auto result = application.exec();
    sessionRecovery.markCleanShutdown();
    return result;
}
