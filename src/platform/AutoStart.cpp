#include "platform/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>

#include <utility>

namespace {
// The installer's uninstall step removes the same value.
const auto valueName = QStringLiteral("DesktopCompanion");

QString runKey(const QString& root) { return root + QStringLiteral("\\Run"); }
// Where the Task Manager notes what the user switched off.
QString approvalKey(const QString& root) { return root + QStringLiteral("\\Explorer\\StartupApproved\\Run"); }
} // namespace

AutoStart::AutoStart(QString command, QString root)
    : command_(std::move(command)), root_(std::move(root))
{
}

QString AutoStart::defaultCommand()
{
    return QStringLiteral("\"%1\" --autostart")
        .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
}

QString AutoStart::defaultRoot()
{
    return QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion");
}

#ifdef _WIN32
bool AutoStart::isAvailable()
{
    return QFile::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/Qt6Core.dll"));
}

bool AutoStart::isEnabled() const
{
    const QSettings run(runKey(root_), QSettings::NativeFormat);
    if (run.value(valueName).toString().compare(command_, Qt::CaseInsensitive) != 0) return false;
    const QSettings approval(approvalKey(root_), QSettings::NativeFormat);
    const auto state = approval.value(valueName).toByteArray();
    return state.isEmpty() || (state.at(0) & 1) == 0;       // odd means switched off
}

bool AutoStart::setEnabled(bool enabled)
{
    QSettings run(runKey(root_), QSettings::NativeFormat);
    if (enabled) {
        run.setValue(valueName, command_);
        // An earlier "off" in the Task Manager would silently win.
        QSettings approval(approvalKey(root_), QSettings::NativeFormat);
        approval.remove(valueName);
        approval.sync();
    } else {
        run.remove(valueName);
    }
    run.sync();
    return run.status() == QSettings::NoError && isEnabled() == enabled;
}
#else
bool AutoStart::isAvailable() { return false; }
bool AutoStart::isEnabled() const { return false; }
bool AutoStart::setEnabled(bool enabled) { return !enabled; }
#endif
