// SPDX-License-Identifier: GPL-3.0-only
#include "InstanceCards.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionViewItem>
#include <QWidget>

#include "GlassTheme.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

namespace Glass {
namespace {
constexpr int FooterHeight = 60;

QRect launchRect(const QRect& rect)
{
    return QRect(rect.right() - 69, rect.bottom() - 45, 31, 31);
}

QRect menuRect(const QRect& rect)
{
    return launchRect(rect).translated(34, 0);
}

QRect nameRect(const QRect& rect)
{
    return QRect(rect.left() + 52, rect.bottom() - 52, qMax(0, rect.width() - 126), 22);
}

void drawChip(QPainter& painter, QRect& space, const QString& value)
{
    if (value.isEmpty() || space.width() < 24)
        return;
    const auto text = painter.fontMetrics().elidedText(value, Qt::ElideRight, space.width() - 14);
    QRect chip = space;
    chip.setWidth(painter.fontMetrics().horizontalAdvance(text) + 14);
    painter.setPen(Qt::NoPen);
    painter.setBrush(tone(QColor("#303136")));
    painter.drawRoundedRect(QRectF(chip), 6, 6);
    painter.setPen(tone(QColor("#c9c8d1")));
    painter.drawText(chip, Qt::AlignCenter, text);
    space.setLeft(chip.right() + 7);
}
}

InstanceInfo instanceInfo(const BaseInstance* instance)
{
    const auto* minecraft = dynamic_cast<const MinecraftInstance*>(instance);
    if (!minecraft || !minecraft->getPackProfile())
        return {};

    const auto versions = minecraft->getPackProfile()->enabledComponentVersions();
    InstanceInfo info{ versions.value(QStringLiteral("net.minecraft")), {} };
    QStringList names;
    // A stable order matters for legacy instances with several loader components.
    for (const auto loader : ModLoaderType::all()) {
        const auto component = loader.componentId();
        if (loader != ModLoaderType::DataPack && component && versions.contains(*component))
            names.append(loader.displayName());
    }
    info.loader = names.join(QStringLiteral(" / "));
    if (info.loader.isEmpty() && !info.version.isEmpty())
        info.loader = QCoreApplication::translate("GlassInstanceCards", "Vanilla");
    return info;
}

InstanceCards::InstanceCards(QObject* parent) : ListViewDelegate(parent)
{
    m_hover.setDuration(130);
    m_hover.setStartValue(0.0);
    m_hover.setEndValue(1.0);
    m_hover.setEasingCurve(QEasingCurve::OutCubic);
}

void InstanceCards::setHovered(const QModelIndex& index, QWidget* viewport)
{
    if (m_hovered == index)
        return;
    m_hover.disconnect(viewport);
    m_hover.stop();
    m_hovered = index;
    if (!animationsEnabled()) {
        viewport->update();
        return;
    }
    viewport->update();
    if (index.isValid()) {
        connect(&m_hover, &QVariantAnimation::valueChanged, viewport, [viewport] { viewport->update(); });
        m_hover.start();
    }
}

void InstanceCards::setMetrics(int width, bool compact)
{
    m_width = width;
    m_compact = compact;
}

void InstanceCards::clearMetadataCache()
{
    m_metadata.clear();
}

QSize InstanceCards::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const
{
    return { m_width, m_compact ? FooterHeight : FooterHeight + qMax(1, m_width * 9 / 25) };
}

InstanceCards::Control InstanceCards::controlAt(const QRect& rect, const QPoint& point)
{
    if (launchRect(rect).contains(point))
        return Control::Launch;
    if (menuRect(rect).contains(point))
        return Control::Menu;
    return Control::None;
}

void InstanceCards::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    editor->setGeometry(QRect(nameRect(option.rect).topLeft(), QSize(nameRect(option.rect).width(), 50)));
}

void InstanceCards::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const auto* instance = static_cast<BaseInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());
    const auto id = index.data(InstanceList::InstanceIDRole).toString();
    const auto* minecraft = dynamic_cast<const MinecraftInstance*>(instance);
    const auto* profile = minecraft ? minecraft->getPackProfile() : nullptr;
    InstanceInfo info;
    if (profile && profile->rowCount() > 0) {
        info = instanceInfo(instance);
    } else if (const auto* cached = m_metadata.object(id)) {
        info = *cached;
    } else {
        info = instanceInfo(instance);
        m_metadata.insert(id, new InstanceInfo(info));
    }
    const QRect rect = opt.rect;
    const bool selected = opt.state.testFlag(QStyle::State_Selected);
    const bool focused = opt.state.testFlag(QStyle::State_HasFocus) && opt.widget && opt.widget->hasFocus();
    const qreal hover = index == m_hovered ? (animationsEnabled() ? m_hover.currentValue().toReal() : 1.0) : 0.0;

    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(rect).adjusted(1, 1, -1, -1), 11, 11);
    painter->setClipPath(shape);

    QLinearGradient surface(rect.topLeft(), rect.bottomRight());
    auto top = selected ? colors().selection : tone(QColor("#292a32"));
    auto bottom = tone(QColor("#222327")).lighter(100 + qRound(17 * hover));
    if (effects() == Effects::Full) {
        top.setAlpha(221);
        bottom.setAlpha(234);
    }
    surface.setColorAt(0, top);
    surface.setColorAt(1, bottom);
    painter->fillRect(rect, surface);

    if (!m_compact) {
        QRect banner = rect;
        banner.setHeight(rect.height() - FooterHeight);
        const auto& atlas = landscapes();
        const uint scene = qChecksum(id.toUtf8()) % 6;
        if (!atlas.isNull()) {
            const int cellWidth = atlas.width() / 2;
            const int cellHeight = atlas.height() / 3;
            const int cropHeight = qMin(cellHeight - 4, (cellWidth - 4) * banner.height() / banner.width());
            const int cropWidth = cropHeight * banner.width() / banner.height();
            const QRect source((scene % 2) * cellWidth + (cellWidth - cropWidth) / 2,
                               (scene / 2) * cellHeight + (cellHeight - cropHeight) / 2, cropWidth, cropHeight);
            painter->drawPixmap(banner, atlas, source);
        } else {
            QLinearGradient fallback(banner.topLeft(), banner.bottomRight());
            fallback.setColorAt(0, colors().focus.darker(270));
            fallback.setColorAt(1, tone(QColor("#292b31")));
            painter->fillRect(banner, fallback);
            opt.icon.paint(painter, QRect(banner.center() - QPoint(21, 21), QSize(42, 42)));
        }
        QLinearGradient shade(banner.topLeft(), banner.bottomLeft());
        shade.setColorAt(0, QColor(16, 14, 29, 14 - qRound(12 * hover)));
        shade.setColorAt(1, QColor(16, 14, 22, 64 - qRound(22 * hover)));
        painter->fillRect(banner, shade);
    }

    const QRect iconBox(rect.left() + 11, rect.bottom() - 47, 33, 33);
    painter->setPen(Qt::NoPen);
    painter->setBrush(tone(QColor("#2b2c32")));
    painter->drawRoundedRect(iconBox, 9, 9);
    opt.icon.paint(painter, iconBox.adjusted(3, 3, -3, -3));
    if (instance && (instance->isRunning() || instance->hasCrashed() || instance->hasVersionBroken())) {
        painter->setPen(QPen(tone(QColor("#292a2f")), 2));
        painter->setBrush(instance->isRunning() ? QColor("#73d4a0") : QColor("#f099a0"));
        painter->drawEllipse(iconBox.bottomRight() - QPoint(2, 2), 5, 5);
    }

    QFont title(opt.font);
    title.setBold(true);
    title.setPointSizeF(qMax(10.0, title.pointSizeF()));
    painter->setFont(title);
    painter->setPen(tone(QColor("#f6f3fc")));
    const QRect titleBounds = nameRect(rect);
    painter->drawText(titleBounds, Qt::AlignVCenter, painter->fontMetrics().elidedText(opt.text, Qt::ElideRight, titleBounds.width()));

    QFont small(opt.font);
    small.setPointSizeF(qMax(8.0, small.pointSizeF() - 1.5));
    painter->setFont(small);
    QRect badges(titleBounds.left(), rect.bottom() - 26, titleBounds.width(), 17);
    drawChip(*painter, badges, info.version);
    drawChip(*painter, badges, info.loader);

    const bool canLaunch = instance && !instance->hasVersionBroken() && !instance->isRunning();
    painter->setPen(Qt::NoPen);
    const auto launchFill = selected && canLaunch ? colors().action : tone(QColor("#33343b"));
    painter->setBrush(launchFill.lighter(100 + qRound(16 * hover)));
    painter->drawRoundedRect(launchRect(rect), 7, 7);
    static const auto play = icon(QStringLiteral("play"));
    static const auto playOnAccent = icon(QStringLiteral("play"), true);
    static const auto more = icon(QStringLiteral("more"));
    (selected && canLaunch ? playOnAccent : play).paint(painter, launchRect(rect).adjusted(7, 7, -7, -7), Qt::AlignCenter, canLaunch ? QIcon::Normal : QIcon::Disabled, selected ? QIcon::On : QIcon::Off);
    more.paint(painter, menuRect(rect).adjusted(7, 7, -7, -7));

    painter->setClipping(false);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(selected ? colors().focus : (focused ? colors().focus.lighter(120) : tone(QColor("#303136")).lighter(100 + qRound(24 * hover))),
                        selected ? 1.9 : 1.0));
    painter->drawPath(shape);
    painter->restore();
}
}
