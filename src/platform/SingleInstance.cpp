#include "platform/SingleInstance.h"

// Windows has its own version in platform/windows.
#ifndef _WIN32
struct SingleInstance::Handles {};

SingleInstance::SingleInstance(const QString&, QObject* parent) : QObject(parent) {}
SingleInstance::~SingleInstance() = default;
bool SingleInstance::isFirst() const noexcept { return true; }
void SingleInstance::requestSettings() {}
void SingleInstance::requestQuit() {}
bool SingleInstance::waitUntilGone(int, const QString&) { return true; }
#endif
