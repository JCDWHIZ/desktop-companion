#pragma once

#include <QObject>
#include <QString>

#include <memory>

// Keeps a second robot from appearing. A later start hands its request to the
// one that is already running and ends.
class SingleInstance final : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(const QString& name = QStringLiteral("DesktopCompanion"),
                            QObject* parent = nullptr);
    ~SingleInstance() override;

    [[nodiscard]] bool isFirst() const noexcept;
    // For a later instance: ask the first one to show its settings or to end.
    void requestSettings();
    void requestQuit();
    // Waits until no instance is left. False after `milliseconds`.
    [[nodiscard]] static bool waitUntilGone(int milliseconds,
                                            const QString& name = QStringLiteral("DesktopCompanion"));

signals:
    void settingsRequested();
    void quitRequested();

private:
    struct Handles;
    std::unique_ptr<Handles> handles_;
};
