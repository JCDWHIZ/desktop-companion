#pragma once

class QWindow;

// Lets mouse input fall through the window to whatever is behind it.
void setWindowInputTransparent(QWindow* window, bool transparent);
