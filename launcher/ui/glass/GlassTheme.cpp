// SPDX-License-Identifier: GPL-3.0-only
#include "GlassTheme.h"

#include <QCoreApplication>
#include <QFile>
#include <QPainter>
#include <QStyleOptionViewItem>
#include <QWidget>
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

    QRect subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const override
    {
        if (element == SE_ItemViewItemCheckIndicator && widget && widget->property("glassResourceList").toBool()) {
            constexpr QSize size(28, 16);
            return QRect(option->rect.center() - QPoint(size.width() / 2, size.height() / 2), size);
        }
        return HintOverrideProxyStyle::subElementRect(element, option, widget);
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override
    {
        if (element != PE_IndicatorItemViewItemCheck || !widget || !widget->property("glassResourceList").toBool()) {
            HintOverrideProxyStyle::drawPrimitive(element, option, painter, widget);
            return;
        }

        const bool enabled = option->state.testFlag(State_Enabled);
        const bool on = option->state.testFlag(State_On);
        const auto track = QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setOpacity(enabled ? 1.0 : 0.55);
        painter->setPen(QPen(on ? Accent : QColor("#666772")));
        painter->setBrush(on ? ActionFill : QColor("#383941"));
        painter->drawRoundedRect(track, 8, 8);
        painter->setPen(Qt::NoPen);
        painter->setBrush(on ? Qt::white : QColor("#c8c7d0"));
        painter->drawEllipse(QPointF(on ? track.right() - 8 : track.left() + 8, track.center().y()), 4.5, 4.5);
        painter->restore();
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
