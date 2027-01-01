#pragma once

#include <QObject>

#include <memory>

class QWindow;

class SystemStateMonitor : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    ~SystemStateMonitor() override = default;

    virtual void attachToWindow(QWindow* window) = 0;

signals:
    void availabilityChanged(bool available);
};

[[nodiscard]] std::unique_ptr<SystemStateMonitor> createSystemStateMonitor();
