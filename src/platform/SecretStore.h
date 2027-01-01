#pragma once

#include <QString>

// Keeps a secret in the Windows Credential Manager, encrypted for the signed-in
// user. Never in the settings, the log or a file of our own.
namespace SecretStore {
[[nodiscard]] QString read(const QString& name);
// An empty secret removes the entry. Returns whether it worked.
bool write(const QString& name, const QString& secret);
}
