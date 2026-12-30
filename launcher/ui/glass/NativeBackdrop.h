// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QtGui/qwindowdefs.h>

class QWidget;

namespace Glass {
void prepareNativeBackdrop(QWidget* window);
bool hasNativeBackdrop(const QWidget* widget);

#ifdef Q_OS_MACOS
bool hasMacBackdrop(WId viewId);
bool setMacBackdrop(QWidget* window, bool enabled);
#endif
}
