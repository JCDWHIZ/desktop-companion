#pragma once

#include <QJsonObject>
#include <QString>

class StructuredLogger final {
public:
    explicit StructuredLogger(QString logDirectory = defaultLogDirectory(),
                              qint64 maximumBytes = 512 * 1024,
                              int retainedFiles = 3);
    ~StructuredLogger();

    StructuredLogger(const StructuredLogger&) = delete;
    StructuredLogger& operator=(const StructuredLogger&) = delete;

    static QString defaultLogDirectory();

    [[nodiscard]] QString logFilePath() const;
    void write(const QString& eventName, const QJsonObject& details = {});
    void installQtMessageHandler();
    void uninstallQtMessageHandler();

private:
    [[nodiscard]] QJsonObject sanitizeDetails(const QJsonObject& details) const;
    void rotateIfNeeded(qint64 incomingBytes);

    QString logDirectory_;
    qint64 maximumBytes_;
    int retainedFiles_;
};
