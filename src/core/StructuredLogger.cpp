#include "core/StructuredLogger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>

#include <utility>

namespace {
QMutex loggerMutex;
StructuredLogger* messageLogger = nullptr;
QtMessageHandler previousMessageHandler = nullptr;
thread_local bool handlingQtMessage = false;

[[nodiscard]] bool isSensitiveKey(const QString& key)
{
    const auto normalized = key.toLower();
    static const auto sensitiveFragments = {
        "content", "credential", "input", "message", "password", "path",
        "secret", "text", "title", "token",
    };

    for (const auto* fragment : sensitiveFragments) {
        if (normalized.contains(QLatin1StringView(fragment))) {
            return true;
        }
    }

    return false;
}

void structuredQtMessageHandler(QtMsgType type,
                                const QMessageLogContext& context,
                                const QString& message)
{
    Q_UNUSED(message);

    if (!handlingQtMessage && messageLogger) {
        handlingQtMessage = true;

        QString severity;
        switch (type) {
        case QtDebugMsg:
            severity = QStringLiteral("debug");
            break;
        case QtInfoMsg:
            severity = QStringLiteral("info");
            break;
        case QtWarningMsg:
            severity = QStringLiteral("warning");
            break;
        case QtCriticalMsg:
            severity = QStringLiteral("critical");
            break;
        case QtFatalMsg:
            severity = QStringLiteral("fatal");
            break;
        }

        QJsonObject details{{QStringLiteral("severity"), severity}};
        if (context.category) {
            details.insert(QStringLiteral("category"),
                           QString::fromLatin1(context.category));
        }
        messageLogger->write(QStringLiteral("qt_message"), details);
        handlingQtMessage = false;
    }

    if (previousMessageHandler) {
        previousMessageHandler(type, context, message);
    }
}
} // namespace

StructuredLogger::StructuredLogger(QString logDirectory,
                                   qint64 maximumBytes,
                                   int retainedFiles)
    : logDirectory_(std::move(logDirectory)),
      maximumBytes_(maximumBytes),
      retainedFiles_(retainedFiles)
{
    QDir().mkpath(logDirectory_);
}

StructuredLogger::~StructuredLogger()
{
    uninstallQtMessageHandler();
}

QString StructuredLogger::defaultLogDirectory()
{
    const auto appDataDirectory = QStandardPaths::writableLocation(
        QStandardPaths::AppLocalDataLocation);
    return QDir(appDataDirectory).filePath(QStringLiteral("logs"));
}

QString StructuredLogger::logFilePath() const
{
    return QDir(logDirectory_).filePath(QStringLiteral("companion.log"));
}

void StructuredLogger::write(const QString& eventName, const QJsonObject& details)
{
    const QJsonObject record{
        {QStringLiteral("event"), eventName},
        {QStringLiteral("timestampUtc"),
         QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("details"), sanitizeDetails(details)},
    };
    const auto line = QJsonDocument(record).toJson(QJsonDocument::Compact) + '\n';

    QMutexLocker lock(&loggerMutex);
    rotateIfNeeded(line.size());

    QFile file(logFilePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        file.write(line);
    }
}

void StructuredLogger::installQtMessageHandler()
{
    QMutexLocker lock(&loggerMutex);
    if (messageLogger == this) {
        return;
    }

    messageLogger = this;
    previousMessageHandler = qInstallMessageHandler(structuredQtMessageHandler);
}

void StructuredLogger::uninstallQtMessageHandler()
{
    QMutexLocker lock(&loggerMutex);
    if (messageLogger != this) {
        return;
    }

    qInstallMessageHandler(previousMessageHandler);
    previousMessageHandler = nullptr;
    messageLogger = nullptr;
}

QJsonObject StructuredLogger::sanitizeDetails(const QJsonObject& details) const
{
    QJsonObject sanitized;
    for (auto iterator = details.constBegin(); iterator != details.constEnd(); ++iterator) {
        if (isSensitiveKey(iterator.key()) || iterator.value().isArray()
            || iterator.value().isObject()) {
            continue;
        }

        if (iterator.value().isString()) {
            sanitized.insert(iterator.key(), iterator.value().toString().left(128));
        } else {
            sanitized.insert(iterator.key(), iterator.value());
        }
    }
    return sanitized;
}

void StructuredLogger::rotateIfNeeded(qint64 incomingBytes)
{
    if (maximumBytes_ <= 0 || retainedFiles_ <= 0) {
        return;
    }

    const auto activePath = logFilePath();
    if (QFileInfo(activePath).size() + incomingBytes <= maximumBytes_) {
        return;
    }

    QFile::remove(activePath + QStringLiteral(".%1").arg(retainedFiles_));
    for (int index = retainedFiles_ - 1; index >= 1; --index) {
        QFile::rename(activePath + QStringLiteral(".%1").arg(index),
                      activePath + QStringLiteral(".%1").arg(index + 1));
    }
    QFile::rename(activePath, activePath + QStringLiteral(".1"));
}
