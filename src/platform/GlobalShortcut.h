#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>

// Ctrl+Alt+Space from anywhere. Windows reports this one combination and no
// other key: this is not a keyboard hook.
class GlobalShortcut final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    explicit GlobalShortcut(QObject* parent = nullptr);
    ~GlobalShortcut() override;

    // False if another program already uses the combination.
    bool setEnabled(bool enabled);

    [[nodiscard]] bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

signals:
    void pressed();

private:
    bool enabled_{false};
};
