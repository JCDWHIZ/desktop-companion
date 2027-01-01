// Renders deterministic contact sheets of the companion's motion.
//
//   RobotPreview sheet.png 8 1 "#6e7382" wave:3.4:0.1 idle:1:0.1
//
// Arguments: output, columns, scale, background, then clip:seconds:step
// entries which play back to back, so transitions are captured as they look.
// An entry like @-6,4 sets what he looks at, in units left/right and up.
//
//   RobotPreview --live wave
//
// plays one clip in real time in a transparent window, for profiling.
//
//   RobotPreview --frames outDir scale clip:seconds:step...
//
// saves each frame as a transparent PNG (0000.png, 0001.png, ...).
#include "character/RobotItem.h"

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQuickWindow>
#include <QtMath>

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 3 && args[1] == QLatin1String("--live")) {
        QQuickWindow::setDefaultAlphaBuffer(true);
        QQuickWindow window;
        window.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        window.setColor(Qt::transparent);
        window.resize(173, 237);
        auto* robot = new RobotItem(window.contentItem());
        robot->setSize(window.size());
        robot->setAnimationClip(args[2]);
        window.show();
        return app.exec();
    }
    const bool dumpFrames = args.size() >= 5 && args[1] == QLatin1String("--frames");
    if (!dumpFrames && args.size() < 6) {
        qCritical("usage: RobotPreview out.png columns scale background clip:seconds:step...");
        qCritical("   or: RobotPreview --frames outDir scale clip:seconds:step...");
        return 2;
    }
    const QString outDir = dumpFrames ? args[2] : QString();
    const int columns = dumpFrames ? 1 : qMax(1, args[2].toInt());
    const qreal scale = args[dumpFrames ? 3 : 3].toDouble();
    const int firstClip = dumpFrames ? 4 : 5;
    if (dumpFrames && !QDir().mkpath(outDir)) {
        qCritical("could not create output directory");
        return 1;
    }
    // Scale 1 is the default size on the desktop, 32 pixels per unit.
    const QSize cell(qRound(32 * robot::View::width * scale), qRound(32 * robot::View::height * scale));

    QQuickWindow::setDefaultAlphaBuffer(true);
    QQuickWindow window;
    window.setColor(Qt::transparent);
    window.resize(cell);
    auto* robot = new RobotItem(window.contentItem());
    robot->setSize(cell);
    robot->setManual(true);
    // Shown beyond the desktop: a hidden window would rebuild its graphics
    // device for every single grab.
    window.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    window.setPosition(-8000, -8000);
    window.show();
    app.processEvents();

    QList<QImage> frames;
    QStringList labels;
    int savedCount = 0;
    for (int i = firstClip; i < args.size(); ++i) {
        if (args[i].startsWith(QLatin1Char('@'))) {     // "@-6,4": look left and up
            const auto at = args[i].mid(1).split(QLatin1Char(','));
            robot->setAttention({at.value(0).toDouble(), at.value(1).toDouble()});
            continue;
        }
        const auto parts = args[i].split(QLatin1Char(':'));
        const double seconds = parts.value(1, "1").toDouble(), step = parts.value(2, "0.1").toDouble();
        robot->setFallDuration(seconds);
        robot->setAnimationClip(parts[0]);
        double sinceShot = step;
        for (int n = 0; n < qRound(seconds * 60); ++n) {
            robot->step(1.0 / 60);
            sinceShot += 1.0 / 60;
            if (sinceShot + 1e-6 < step) continue;
            sinceShot = 0;
            QImage shot = window.grabWindow();
            if (dumpFrames) {
                shot.setDevicePixelRatio(1);
                const QString file = QDir(outDir).filePath(QStringLiteral("%1.png").arg(savedCount++, 4, 10, QLatin1Char('0')));
                if (!shot.save(file)) { qCritical("failed saving frame"); return 1; }
            } else {
                frames << shot;
                labels << QStringLiteral("%1 %2").arg(parts[0]).arg((n + 1) / 60.0, 0, 'f', 2);
            }
        }
    }
    if (dumpFrames) {
        if (savedCount == 0) { qCritical("nothing was rendered"); return 1; }
        return 0;
    }
    if (frames.isEmpty() || frames.first().isNull()) { qCritical("nothing was rendered"); return 1; }

    const QSize tile = frames.first().size();
    const int rows = int((frames.size() + columns - 1) / columns);
    QImage sheet(tile.width() * columns, tile.height() * rows, QImage::Format_ARGB32_Premultiplied);
    sheet.fill(QColor(args[4]));
    QPainter painter(&sheet);
    painter.setPen(QColor(255, 255, 255, 170));
    for (int i = 0; i < frames.size(); ++i) {
        const QPoint at(tile.width() * (i % columns), tile.height() * (i / columns));
        QImage frame = frames[i];
        frame.setDevicePixelRatio(1);
        painter.drawImage(at, frame);
        painter.drawText(at + QPoint(6, 14), labels[i]);
    }
    return sheet.save(args[1]) ? 0 : 1;
}
