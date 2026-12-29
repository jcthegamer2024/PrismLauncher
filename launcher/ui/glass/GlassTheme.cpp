// SPDX-License-Identifier: GPL-3.0-only
#include "GlassTheme.h"

#include <QCoreApplication>
#include <QFile>
#include <QStyleFactory>

#include "ui/themes/HintOverrideProxyStyle.h"

namespace Glass {
namespace {
class Style final : public HintOverrideProxyStyle {
   public:
    using HintOverrideProxyStyle::HintOverrideProxyStyle;

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        if (metric == PM_ScrollBarExtent)
            return 12;
        return HintOverrideProxyStyle::pixelMetric(metric, option, widget);
    }
};
}

const QPixmap& landscapes()
{
    static const QPixmap atlas(QStringLiteral(":/glass/landscapes.jpg"));
    return atlas;
}

QStyle* Theme::createStyle()
{
    return new Style(QStyleFactory::create(qtTheme()));
}

QIcon icon(const QString& name)
{
    return QIcon(QStringLiteral(":/glass/icons/") + name + QStringLiteral(".svg"));
}

QString Theme::id()
{
    return ThemeId;
}

QString Theme::name()
{
    return QCoreApplication::translate("GlassTheme", "Glass");
}

QString Theme::tooltip()
{
    return QCoreApplication::translate("GlassTheme", "Dark glass with a redesigned instance browser");
}

bool Theme::hasStyleSheet()
{
    return true;
}

QString Theme::appStyleSheet()
{
    QFile file(QStringLiteral(":/glass/glass.qss"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).replace("@accent", Accent.name()).replace("@action", ActionFill.name());
}

QPalette Theme::colorScheme()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#191a1e"));
    palette.setColor(QPalette::Base, QColor("#1c1d21"));
    palette.setColor(QPalette::AlternateBase, QColor("#24252a"));
    palette.setColor(QPalette::Button, QColor("#2b2c32"));
    palette.setColor(QPalette::WindowText, QColor("#efedf3"));
    palette.setColor(QPalette::Text, palette.windowText().color());
    palette.setColor(QPalette::ButtonText, palette.windowText().color());
    palette.setColor(QPalette::ToolTipBase, QColor("#28292f"));
    palette.setColor(QPalette::ToolTipText, palette.windowText().color());
    palette.setColor(QPalette::PlaceholderText, QColor("#aaa8b4"));
    palette.setColor(QPalette::Highlight, ActionFill);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, Accent.lighter(116));
    palette.setColor(QPalette::LinkVisited, Accent);
    return fadeInactive(palette, 0.56, QColor("#222327"));
}
}
