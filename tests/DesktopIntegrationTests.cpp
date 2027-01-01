#undef NDEBUG
#include "platform/AutoStart.h"
#include "platform/SecretStore.h"
#include "platform/SingleInstance.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSettings>
#include <QUuid>

#include <cassert>
#include <iostream>
#include <memory>

namespace {
void testAutoStart()
{
    // A key of its own: the real start-up entries are never touched.
    const auto root = QStringLiteral("HKEY_CURRENT_USER\\Software\\DesktopCompanionTests\\")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto run = root + QStringLiteral("\\Run");
    const auto approval = root + QStringLiteral("\\Explorer\\StartupApproved\\Run");
    const auto name = QStringLiteral("DesktopCompanion");
    AutoStart autoStart(QStringLiteral("\"C:\\Some Folder\\DesktopCompanion.exe\" --autostart"), root);

    assert(!autoStart.isEnabled());
    assert(autoStart.setEnabled(true));
    assert(autoStart.isEnabled());
    assert(QSettings(run, QSettings::NativeFormat).value(name).toString()
           == QStringLiteral("\"C:\\Some Folder\\DesktopCompanion.exe\" --autostart"));

    // Switched off in the Task Manager, then on again here.
    QSettings(approval, QSettings::NativeFormat).setValue(name, QByteArray::fromHex("030000000102030405060708"));
    assert(!autoStart.isEnabled());
    assert(autoStart.setEnabled(true));
    assert(autoStart.isEnabled());
    QSettings(approval, QSettings::NativeFormat).setValue(name, QByteArray::fromHex("020000000000000000000000"));
    assert(autoStart.isEnabled());

    // An entry for a copy somewhere else is not ours.
    assert(!AutoStart(QStringLiteral("\"D:\\Other.exe\" --autostart"), root).isEnabled());

    assert(autoStart.setEnabled(false));
    assert(!autoStart.isEnabled());
    assert(!QSettings(run, QSettings::NativeFormat).contains(name));

    QSettings(root, QSettings::NativeFormat).clear();
}

void testSecretStore()
{
    const auto name = QStringLiteral("test-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    assert(SecretStore::read(name).isEmpty());
    assert(SecretStore::write(name, QString::fromUtf8("k\xC3\xA9y-1")));
    assert(SecretStore::read(name) == QString::fromUtf8("k\xC3\xA9y-1"));
    assert(SecretStore::write(name, QStringLiteral("two")) && SecretStore::read(name) == QStringLiteral("two"));
    assert(SecretStore::write(name, {}) && SecretStore::read(name).isEmpty());
    assert(SecretStore::write(name, {}));       // removing nothing is fine
}

void testSingleInstance()
{
    const auto name = QStringLiteral("DesktopCompanionTest-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto first = std::make_unique<SingleInstance>(name);
    assert(first->isFirst());
    int settings = 0, quit = 0;
    QObject::connect(first.get(), &SingleInstance::settingsRequested, [&settings] { ++settings; });
    QObject::connect(first.get(), &SingleInstance::quitRequested, [&quit] { ++quit; });
    const auto waitFor = [](const int& count, int wanted) {
        for (QElapsedTimer timer = [] { QElapsedTimer t; t.start(); return t; }(); count < wanted && timer.elapsed() < 3000;)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return count == wanted;
    };
    {
        SingleInstance second(name);
        assert(!second.isFirst());
        second.requestSettings();
        assert(waitFor(settings, 1));
        assert(quit == 0);
        second.requestQuit();
        assert(waitFor(quit, 1));
        assert(settings == 1);
    }
    assert(!SingleInstance::waitUntilGone(100, name));
    first.reset();
    assert(SingleInstance::waitUntilGone(100, name));
    assert(SingleInstance(name).isFirst());
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    testAutoStart();
    testSecretStore();
    testSingleInstance();
    std::cout << "DesktopIntegrationTests passed\n";
    return 0;
}
