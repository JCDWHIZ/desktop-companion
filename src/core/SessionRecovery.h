#pragma once

#include <QString>

class StructuredLogger;

class SessionRecovery final {
public:
    explicit SessionRecovery(StructuredLogger& logger,
                             QString stateFilePath = defaultStateFilePath());

    static QString defaultStateFilePath();

    [[nodiscard]] bool start();
    void markCleanShutdown();

private:
    StructuredLogger& logger_;
    QString stateFilePath_;
    bool started_{false};
    bool cleanShutdownRecorded_{false};
};
