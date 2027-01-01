#include "platform/WindowInput.h"

#include <QWindow>

// Windows has its own version in platform/windows.
#ifndef _WIN32
void setWindowInputTransparent(QWindow* window, bool transparent)
{
    window->setFlag(Qt::WindowTransparentForInput, transparent);
}
#endif
