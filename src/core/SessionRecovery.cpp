#include "core/SessionRecovery.h"

#include "core/StructuredLogger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <utility>

SessionRecovery::SessionRecovery(StructuredLogger& logger, QString stateFilePath)
    : logger_(logger), stateFilePath_(std::move(stateFilePath))
{
}

QString SessionRecovery::defaultStateFilePath()
{
    const auto appDataDirectory = QStandardPaths::writableLocation(
        QStandardPaths::AppLocalDataLocation);
    return QDir(appDataDirectory).filePath(QStringLiteral("active-session.json"));
}

bool SessionRecovery::start()
{
    const auto recoveredPreviousSession = QFile::exists(stateFilePath_);
    QDir().mkpath(QFileInfo(stateFilePath_).dir().path());

    QSaveFile stateFile(stateFilePath_);
    if (stateFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        const QJsonObject state{
            {QStringLiteral("startedAtUtc"),
             QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        };
        stateFile.write(QJsonDocument(state).toJson(QJsonDocument::Compact));
        stateFile.commit();
    }

    started_ = true;
    if (recoveredPreviousSession) {
        logger_.write(QStringLiteral("session_recovery_detected"));
    }
    return recoveredPreviousSession;
}

void SessionRecovery::markCleanShutdown()
{
    if (!started_ || cleanShutdownRecorded_) {
        return;
    }

    logger_.write(QStringLiteral("application_stopped"));
    QFile::remove(stateFilePath_);
    cleanShutdownRecorded_ = true;
}
