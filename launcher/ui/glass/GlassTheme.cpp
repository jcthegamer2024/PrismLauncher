// SPDX-License-Identifier: GPL-3.0-only
#include "GlassTheme.h"

#include <cmath>

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListView>
#include <QSplitter>
#include <QTextBrowser>
#include <QFile>
#include <QPainter>
#include <QStyleOptionViewItem>
#include <QWidget>
#include <QStyleFactory>

#include "Application.h"
#include "settings/SettingsObject.h"
#include "ui/themes/HintOverrideProxyStyle.h"

namespace Glass {
namespace {
QColor mix(const QColor& from, const QColor& to, qreal amount)
{
    return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * amount,
                            from.greenF() + (to.greenF() - from.greenF()) * amount,
                            from.blueF() + (to.blueF() - from.blueF()) * amount);
}

qreal luminance(const QColor& color)
{
    const auto linear = [](qreal component) {
        return component <= 0.04045 ? component / 12.92 : std::pow((component + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

AccentColors makeAccentColors(const QColor& accent)
{
    auto focus = accent;
    auto action = mix(accent, Qt::black, 0.24);
    auto hover = mix(accent, Qt::black, 0.13);
    // Keep focus and links visible on charcoal, and white labels readable on any custom fill.
    while (luminance(focus) < 0.32)
        focus = mix(focus, Qt::white, 0.1);
    const auto darkenForWhiteText = [](QColor color) {
        while (luminance(color) > 0.18)
            color = mix(color, Qt::black, 0.08);
        return color;
    };
    action = darkenForWhiteText(action);
    hover = darkenForWhiteText(hover);
    return { focus, action, hover, mix(QColor("#25262c"), focus, 0.24), mix(focus, Qt::white, 0.24) };
}

AccentColors activeColors = makeAccentColors(QColor(DefaultAccent));

class Style final : public HintOverrideProxyStyle {
   public:
    using HintOverrideProxyStyle::HintOverrideProxyStyle;

    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* data) const override
    {
        if (hint == SH_UnderlineShortcut)
            return (QGuiApplication::keyboardModifiers() & Qt::AltModifier) != 0;
        return HintOverrideProxyStyle::styleHint(hint, option, widget, data);
    }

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
        if (element != PE_IndicatorItemViewItemCheck) {
            HintOverrideProxyStyle::drawPrimitive(element, option, painter, widget);
            return;
        }

        const bool enabled = option->state.testFlag(State_Enabled);
        const bool on = option->state.testFlag(State_On);
        const bool partial = option->state.testFlag(State_NoChange);
        const bool resourceSwitch = widget && widget->property("glassResourceList").toBool();
        const auto track = QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setOpacity(enabled ? 1.0 : 0.55);
        if (!resourceSwitch) {
            const qreal size = qMin(16.0, qMin(track.width(), track.height()));
            const QRectF box(track.center() - QPointF(size / 2, size / 2), QSizeF(size, size));
            painter->setPen(QPen(on || partial ? colors().focus : QColor("#767784")));
            painter->setBrush(on || partial ? colors().action : QColor("#23242b"));
            painter->drawRoundedRect(box, 4, 4);
            if (on || partial) {
                const auto center = box.center();
                painter->setPen(QPen(Qt::white, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                if (partial) {
                    painter->drawLine(center - QPointF(3.5, 0), center + QPointF(3.5, 0));
                } else {
                    const QPointF mark[]{ center + QPointF(-3.8, 0), center + QPointF(-1, 2.6), center + QPointF(3.9, -2.8) };
                    painter->drawPolyline(mark, 3);
                }
            }
            painter->restore();
            return;
        }

        painter->setPen(QPen(on ? colors().focus : QColor("#666772")));
        painter->setBrush(on ? colors().action : QColor("#383941"));
        painter->drawRoundedRect(track, 8, 8);
        painter->setPen(Qt::NoPen);
        painter->setBrush(on ? Qt::white : QColor("#c8c7d0"));
        painter->drawEllipse(QPointF(on ? track.right() - 8 : track.left() + 8, track.center().y()), 4.5, 4.5);
        painter->restore();
    }
};
}

QColor selectedAccent()
{
    auto* app = APPLICATION_DYN;
    const auto saved = app && app->settings() ? app->settings()->get(AccentSetting).toString() : QString();
    const QColor color(saved);
    return color.isValid() ? QColor::fromRgb(color.rgb()) : QColor(DefaultAccent);
}

const AccentColors& colors()
{
    return activeColors;
}

bool isActive()
{
    auto* app = APPLICATION_DYN;
    return app && app->settings() && app->settings()->get("ApplicationTheme").toString() == QLatin1String(ThemeId);
}

void arrangeDiscovery(QHBoxLayout* toolbar, QLineEdit* search, QComboBox* sort, QSplitter* splitter, QListView* results, QTextBrowser* details)
{
    toolbar->removeWidget(search);
    toolbar->insertWidget(0, search, 1);
    toolbar->insertWidget(1, sort);
    toolbar->setSpacing(7);

    search->setClearButtonEnabled(true);
    search->setMinimumWidth(120);
    search->setAccessibleName(QCoreApplication::translate("Glass", "Search projects"));
    search->addAction(icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    sort->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sort->setMinimumContentsLength(13);
    sort->setMaximumWidth(200);
    QObject::connect(sort, &QComboBox::currentTextChanged, sort, &QWidget::setToolTip);
    sort->setAccessibleName(QCoreApplication::translate("Glass", "Sort results"));

    splitter->setProperty("glassDiscovery", true);
    splitter->setHandleWidth(10);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 3);
    splitter->setStretchFactor(2, 2);
    splitter->setSizes({ 190, 430, 320 });
    results->setProperty("glassDiscoveryResults", true);
    results->setMinimumWidth(200);
    results->setMouseTracking(true);
    results->setIconSize({ 40, 40 });
    results->setAlternatingRowColors(false);
    details->setProperty("glassDiscoveryDetails", true);
    details->setMinimumWidth(190);
    details->document()->setDocumentMargin(13);
}

const QPixmap& landscapes()
{
    static const QPixmap atlas(QStringLiteral(":/glass/landscapes.jpg"));
    return atlas;
}

QStyle* Theme::createStyle()
{
    activeColors = makeAccentColors(selectedAccent());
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
    const auto& palette = colors();
    return QString::fromUtf8(file.readAll())
        .replace("@accent", palette.focus.name())
        .replace("@actionHover", palette.hover.name())
        .replace("@action", palette.action.name())
        .replace("@selection", palette.selection.name());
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
    palette.setColor(QPalette::Highlight, colors().action);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, colors().link);
    palette.setColor(QPalette::LinkVisited, colors().focus);
    palette = fadeInactive(palette, 0.56, QColor("#222327"));
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        palette.setColor(QPalette::Disabled, role, QColor("#9b98a5"));
    return palette;
}
}
