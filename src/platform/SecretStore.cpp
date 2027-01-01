#include "platform/SecretStore.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <wincred.h>

namespace {
std::wstring targetOf(const QString& name) { return (QStringLiteral("JCDWHIZ/DesktopCompanion/") + name).toStdWString(); }
} // namespace

QString SecretStore::read(const QString& name)
{
    PCREDENTIALW credential{};
    if (!CredReadW(targetOf(name).c_str(), CRED_TYPE_GENERIC, 0, &credential)) return {};
    const auto secret = QString::fromUtf8(reinterpret_cast<const char*>(credential->CredentialBlob),
                                          static_cast<qsizetype>(credential->CredentialBlobSize));
    CredFree(credential);
    return secret;
}

bool SecretStore::write(const QString& name, const QString& secret)
{
    auto target = targetOf(name);
    if (secret.isEmpty())
        return CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
    auto blob = secret.toUtf8();
    if (blob.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE) return false;
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target.data();
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    credential.CredentialBlobSize = static_cast<DWORD>(blob.size());
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;    // stays on this computer
    const bool written = CredWriteW(&credential, 0) != 0;
    blob.fill('\0');
    return written;
}
#else
QString SecretStore::read(const QString&) { return {}; }
bool SecretStore::write(const QString&, const QString& secret) { return secret.isEmpty(); }
#endif
