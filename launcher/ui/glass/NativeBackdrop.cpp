// SPDX-License-Identifier: GPL-3.0-only
#include "NativeBackdrop.h"

#include <QEvent>
#include <QGuiApplication>
#include <QStyle>
#include <QTimer>
#include <QWindow>

#include "GlassTheme.h"

#if defined(Q_OS_WIN)
#include <qt_windows.h>
#include <dwmapi.h>
#elif defined(GLASS_KWINDOWSYSTEM)
#include <KWindowEffects>
#endif

namespace Glass {
namespace {
constexpr auto backdropProperty = "glassNativeBackdrop";

bool applyBackdrop(QWidget* window, bool enabled)
{
#ifdef Q_OS_MACOS
    return setMacBackdrop(window, enabled);
#elif defined(Q_OS_WIN)
    const auto hwnd = reinterpret_cast<HWND>(window->internalWinId());
    // Documented values, also usable with SDKs older than Windows 11 22H2.
    constexpr auto backdropAttribute = static_cast<DWORD>(38);  // DWMWA_SYSTEMBACKDROP_TYPE
    constexpr int desktopAcrylic = 3;                            // DWMSBT_TRANSIENTWINDOW
    constexpr int defaultBackdrop = 0;                           // DWMSBT_AUTO
    if (enabled && FAILED(DwmSetWindowAttribute(hwnd, backdropAttribute, &desktopAcrylic, sizeof(desktopAcrylic))))
        return false;  // Windows 10 has no supported equivalent for a Win32 HWND.
    if (enabled) {
        const MARGINS entireClient{ -1, -1, -1, -1 };
        if (SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd, &entireClient)))
            return true;
    }
    DwmSetWindowAttribute(hwnd, backdropAttribute, &defaultBackdrop, sizeof(defaultBackdrop));
    const MARGINS defaultFrame{};
    DwmExtendFrameIntoClientArea(hwnd, &defaultFrame);
#elif defined(GLASS_KWINDOWSYSTEM)
    const bool available = enabled && KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
    KWindowEffects::enableBlurBehind(window->windowHandle(), available);
    return available;
#else
    Q_UNUSED(window);
    Q_UNUSED(enabled);
#endif
    return false;
}

class BackdropController final : public QObject {
   public:
    explicit BackdropController(QWidget* window) : QObject(window), m_window(window)
    {
        setObjectName(QStringLiteral("glassBackdropController"));
        // Qt needs an alpha-capable native surface from its first creation.
        m_window->setAttribute(Qt::WA_TranslucentBackground);
        // Keep Qt's background painting so the stylesheet can select an opaque fallback or a translucent fill.
        m_window->setAttribute(Qt::WA_NoSystemBackground, false);
        m_window->installEventFilter(this);
    }

   protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        switch (event->type()) {
            case QEvent::Show:
            case QEvent::StyleChange:
            case QEvent::WinIdChange:
            case QEvent::WindowActivate:
                if (!m_pending) {
                    m_pending = true;
                    QTimer::singleShot(0, this, [this] {
                        m_pending = false;
                        refresh();
                    });
                }
                break;
            default:
                break;
        }
        return false;
    }

   private:
    void refresh()
    {
        if (!m_window->internalWinId() || !m_window->windowHandle())
            return;
        const bool previous = hasNativeBackdrop(m_window);
        const bool enabled = isActive() && effects() != Effects::Off;
        const bool active = (enabled || previous) && applyBackdrop(m_window, enabled);
        if (previous == active)
            return;

        m_window->setProperty(backdropProperty, active);
        m_window->style()->unpolish(m_window);
        m_window->style()->polish(m_window);
        m_window->update();
    }

    QWidget* m_window;
    bool m_pending = false;
};
}

void prepareNativeBackdrop(QWidget* window)
{
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN) || defined(GLASS_KWINDOWSYSTEM)
    if (!isActive() || !window->isWindow() || window->internalWinId() || window->windowFlags().testFlag(Qt::FramelessWindowHint)
        || window->windowFlags().testFlag(Qt::BypassWindowManagerHint))
        return;
    const auto platform = QGuiApplication::platformName();
#if defined(Q_OS_MACOS)
    if (platform != QLatin1String("cocoa"))
        return;
#elif defined(Q_OS_WIN)
    if (platform != QLatin1String("windows"))
        return;
#else
    if (platform != QLatin1String("xcb") && !platform.startsWith(QLatin1String("wayland")))
        return;
#endif
    if (!window->findChild<QObject*>(QStringLiteral("glassBackdropController"), Qt::FindDirectChildrenOnly))
        new BackdropController(window);
#else
    Q_UNUSED(window);
#endif
}

bool hasNativeBackdrop(const QWidget* widget)
{
    return widget->window()->property(backdropProperty).toBool();
}
}
