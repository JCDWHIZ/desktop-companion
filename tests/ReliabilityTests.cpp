// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "core/SessionRecovery.h"
#include "core/StructuredLogger.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>

#include <cassert>
#include <iostream>

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    QTemporaryDir directory;
    assert(directory.isValid());

    StructuredLogger logger(directory.path(), 256, 2);
    logger.write(QStringLiteral("behavior_state_changed"), {
        {QStringLiteral("state"), QStringLiteral("idle")},
        {QStringLiteral("windowTitle"), QStringLiteral("must not be logged")},
    });

    QFile logFile(logger.logFilePath());
    assert(logFile.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto record = QJsonDocument::fromJson(logFile.readLine()).object();
    const auto details = record.value(QStringLiteral("details")).toObject();
    assert(details.value(QStringLiteral("state")).toString() == QStringLiteral("idle"));
    assert(!details.contains(QStringLiteral("windowTitle")));
    logFile.close();

    logger.write(QStringLiteral("rotation_test"), {
        {QStringLiteral("state"), QString(200, QLatin1Char('x'))},
    });
    logger.write(QStringLiteral("rotation_test"), {
        {QStringLiteral("state"), QString(200, QLatin1Char('y'))},
    });
    assert(QFile::exists(logger.logFilePath() + QStringLiteral(".1")));

    const auto stateFilePath = directory.filePath(QStringLiteral("active-session.json"));
    SessionRecovery firstSession(logger, stateFilePath);
    assert(!firstSession.start());

    SessionRecovery recoveredSession(logger, stateFilePath);
    assert(recoveredSession.start());
    recoveredSession.markCleanShutdown();
    assert(!QFile::exists(stateFilePath));

    std::cout << "ReliabilityTests passed\n";
    return 0;
}
