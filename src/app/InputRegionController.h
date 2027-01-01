#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

class QQuickItem;
class QWindow;

// Only the robot himself takes clicks; the empty part of his window does not
// get in the way of what is behind it.
class InputRegionController final : public QObject {
    Q_OBJECT

public:
    explicit InputRegionController(QObject* parent = nullptr);

    void attach(QWindow* window, QQuickItem* character);
    void setClickThrough(bool enabled);
    // Keeps input while a drag is in progress.
    void setCaptured(bool captured);

private:
    void update();

    QPointer<QWindow> window_;
    QPointer<QQuickItem> character_;
    QTimer timer_;
    bool clickThrough_{false};
    bool captured_{false};
};
