#include "platform/WindowInput.h"

#include <QWindow>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

void setWindowInputTransparent(QWindow* window, bool transparent)
{
    // Changed directly: toggling the matching Qt flag recreates the window.
    const auto handle = reinterpret_cast<HWND>(window->winId());
    const LONG_PTR style = GetWindowLongPtrW(handle, GWL_EXSTYLE);
    const LONG_PTR wanted = transparent ? style | WS_EX_LAYERED | WS_EX_TRANSPARENT : style & ~LONG_PTR{WS_EX_TRANSPARENT};
    if (wanted != style) SetWindowLongPtrW(handle, GWL_EXSTYLE, wanted);
}
