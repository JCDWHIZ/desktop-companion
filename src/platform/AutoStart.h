#pragma once

#include <QString>

// Starting with Windows, for the current user only. The registry is the only
// record, so the setting always shows what Windows will really do.
class AutoStart final {
public:
    // `root` replaces the Windows key in tests.
    explicit AutoStart(QString command = defaultCommand(), QString root = defaultRoot());

    // Only an installed copy can start by itself: a development build needs the
    // paths that start.ps1 sets up.
    [[nodiscard]] static bool isAvailable();
    [[nodiscard]] static QString defaultCommand();
    [[nodiscard]] static QString defaultRoot();

    // False as well when it was switched off in the Task Manager.
    [[nodiscard]] bool isEnabled() const;
    // Returns whether Windows accepted the change.
    bool setEnabled(bool enabled);

private:
    QString command_;
    QString root_;
};
