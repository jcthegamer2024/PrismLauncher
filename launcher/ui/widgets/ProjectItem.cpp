#include "ProjectItem.h"

#include <QApplication>

#include <QDebug>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QWidget>
#include "modplatform/ModIndex.h"
#include "ui/glass/GlassTheme.h"
#include "Common.h"

ProjectItemDelegate::ProjectItemDelegate(QWidget* parent) : QStyledItemDelegate(parent) {}

void ProjectItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    if (opt.widget && opt.widget->property("glassDiscoveryResults").toBool()) {
        paintGlass(painter, opt, index);
        painter->restore();
        return;
    }

    auto isInstalled = index.data(UserDataTypes::INSTALLED).toBool();
    auto isChecked = opt.checkState == Qt::Checked;
    auto isSelected = option.state & QStyle::State_Selected;

    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();

    auto rect = opt.rect;

    bool windows = style->objectName().startsWith("windows");

    if (!windows)
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

    if (isSelected) {
        if (windows)
            painter->fillRect(rect, opt.palette.highlight());

        painter->setPen(opt.palette.highlightedText().color());
    }

    if (opt.features & QStyleOptionViewItem::HasCheckIndicator) {
        QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);
        style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &checkboxOpt, painter, opt.widget);

        rect.setX(checkboxOpt.rect.right());
    }

    if (!isSelected && !isChecked && isInstalled) {
        painter->setOpacity(0.4);  // Fade out the entire item
    }
    // The default icon size will be a square (and height is usually the lower value).
    auto icon_width = rect.height();
    int icon_x_margin = (rect.height() - icon_width) / 2;

    if (!opt.icon.isNull()) {  // Icon painting
        auto icon_height = 0;
        {
            auto icon_size = opt.decorationSize;
            icon_width = icon_size.width();
            icon_height = icon_size.height();

            icon_x_margin = (rect.height() - icon_height) / 2;  // use same margins for consistency
        }

        // Centralize icon with a margin to separate from the other elements
        int x = rect.x() + icon_x_margin;
        int y = rect.y() + icon_x_margin;

        if (opt.features & QStyleOptionViewItem::HasCheckIndicator) {
            rect.translate(icon_x_margin / 2, 0);
        }

        // Prevent 'scaling null pixmap' warnings
        if (icon_width > 0 && icon_height > 0) {
            opt.icon.paint(painter, x, y, icon_width, icon_height);
        }
    }

    // Change the rect so that funther painting is easier
    auto remaining_width = rect.width() - icon_width - 2 * icon_x_margin;
    rect.setRect(rect.x() + icon_width + 2 * icon_x_margin, rect.y(), remaining_width, rect.height());

    int title_height = 0;

    {  // Title painting
        auto title = index.data(UserDataTypes::TITLE).toString();

        painter->save();

        auto font = opt.font;
        if (isChecked) {
            font.setBold(true);
        }
        if (isInstalled) {
            title = tr("%1 [installed]").arg(title);
        }

        font.setPointSize(font.pointSize() + 2);
        painter->setFont(font);

        title_height = QFontMetrics(font).height();

        // On the top, aligned to the left after the icon
        painter->drawText(rect.x(), rect.y() + title_height, title);

        painter->restore();
    }

    {  // Description painting
        auto description = index.data(UserDataTypes::DESCRIPTION).toString().simplified();

        QTextLayout text_layout(description, opt.font);

        qreal height = 0;
        auto cut_text = viewItemTextLayout(text_layout, remaining_width, height);

        // Get first line unconditionally
        description = cut_text.first().second;
        auto num_lines = 1;

        // Get second line, elided if needed
        if (cut_text.size() > 1) {
            // 2.5x so because there should be some margin left from the 2x so things don't get too squishy.
            if (rect.height() - title_height <= 2.5 * opt.fontMetrics.height()) {
                // If there's not enough space, show only a single line, elided.
                description = opt.fontMetrics.elidedText(description, opt.textElideMode, cut_text.at(0).first);
            } else {
                if (cut_text.size() > 2) {
                    description += opt.fontMetrics.elidedText(cut_text.at(1).second, opt.textElideMode, cut_text.at(1).first);
                } else {
                    description += cut_text.at(1).second;
                }
                num_lines += 1;
            }
        }

        int description_x = rect.x();

        // Have the y-value be set based on the number of lines in the description, to centralize the
        // description text with the space between the base and the title.
        int description_y = rect.y() + title_height + (rect.height() - title_height) / 2;
        if (num_lines == 1)
            description_y -= opt.fontMetrics.height() / 2;
        else
            description_y -= opt.fontMetrics.height();

        // On the bottom, aligned to the left after the icon, and featuring at most two lines of text (with some margin space to spare)
        painter->drawText(description_x, description_y, remaining_width, num_lines * opt.fontMetrics.height(), Qt::TextWordWrap,
                          description);
    }

    painter->restore();
}

QSize ProjectItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto size = QStyledItemDelegate::sizeHint(option, index);
    if (option.widget && option.widget->property("glassDiscoveryResults").toBool())
        size.setHeight(qMax(69, option.fontMetrics.height() * 3 + 15));
    return size;
}

void ProjectItemDelegate::paintGlass(QPainter* painter, const QStyleOptionViewItem& opt, const QModelIndex& index) const
{
    const bool selected = opt.state.testFlag(QStyle::State_Selected);
    const bool hovered = opt.state.testFlag(QStyle::State_MouseOver);
    const bool checked = opt.checkState == Qt::Checked;
    const bool installed = index.data(UserDataTypes::INSTALLED).toBool();
    const auto* style = opt.widget->style();
    const QRect row = opt.rect.adjusted(4, 3, -4, -3);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->setPen(opt.state.testFlag(QStyle::State_HasFocus) ? Glass::colors().focus : Glass::tone(QColor("#303138")));
    painter->setBrush(selected ? Glass::colors().selection : hovered ? Glass::tone(QColor("#2b2d35")) : Glass::tone(QColor("#24252b")));
    painter->drawRoundedRect(QRectF(row), 8, 8);

    const QRect artwork(row.left() + 10, row.center().y() - 20, 40, 40);
    painter->save();
    QPainterPath clip;
    clip.addRoundedRect(QRectF(artwork), 7, 7);
    painter->setClipPath(clip);
    painter->fillRect(artwork, Glass::tone(QColor("#32343d")));
    const auto image = opt.icon.isNull() ? Glass::icon(QStringLiteral("cube")) : opt.icon;
    image.paint(painter, artwork);
    painter->restore();

    const bool checkable = opt.features.testFlag(QStyleOptionViewItem::HasCheckIndicator);
    QRect content = row.adjusted(60, 5, -10, -5);
    if (checkable) {
        const auto checkbox = makeCheckboxStyleOption(opt, style);
        style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &checkbox, painter, opt.widget);
        content.setRight(checkbox.rect.left() - 10);
    }

    const auto pack = index.data(Qt::UserRole).value<ModPlatform::IndexedPack::Ptr>();
    const QString author = pack && !pack->authors.isEmpty() ? pack->authors.first().name : QString{};
    const QString badgeText = installed ? tr("Installed") : checked ? tr("Selected") : QString{};
    const int lineHeight = opt.fontMetrics.height();
    const bool showBadge = !badgeText.isEmpty();
    int y = content.center().y() - lineHeight * 3 / 2;
    QFont titleFont = opt.font;
    titleFont.setBold(true);
    painter->setFont(titleFont);
    painter->setPen(opt.palette.text().color());
    const auto title = index.data(UserDataTypes::TITLE).toString();
    painter->drawText(QRect(content.x(), y, content.width(), lineHeight), Qt::AlignVCenter,
                      QFontMetrics(titleFont).elidedText(title, Qt::ElideRight, content.width()));
    y += lineHeight;

    painter->setFont(opt.font);
    painter->setPen(Glass::tone(QColor("#c0bdca")));
    const auto description = index.data(UserDataTypes::DESCRIPTION).toString().simplified();
    const auto subtitle = description.isEmpty() ? author : description;
    if (!showBadge && !subtitle.isEmpty()) {
        QTextLayout lines(subtitle, opt.font);
        QTextOption wrap;
        wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        lines.setTextOption(wrap);
        lines.beginLayout();
        auto first = lines.createLine();
        if (first.isValid()) {
            first.setLineWidth(content.width());
            first.draw(painter, QPointF(content.x(), y));
            const auto remainder = subtitle.mid(first.textLength()).trimmed();
            painter->drawText(QRect(content.x(), y + lineHeight, content.width(), lineHeight), Qt::AlignVCenter,
                              opt.fontMetrics.elidedText(remainder, Qt::ElideRight, qMax(0, content.width() - 4)));
        }
        lines.endLayout();
    } else {
        painter->drawText(QRect(content.x(), y, content.width(), lineHeight), Qt::AlignVCenter,
                          opt.fontMetrics.elidedText(subtitle, Qt::ElideRight, qMax(0, content.width() - 4)));
    }

    if (showBadge) {
        y += lineHeight + 1;
        const QRect badge(content.x(), y, opt.fontMetrics.horizontalAdvance(badgeText) + 12, lineHeight);
        painter->setPen(Qt::NoPen);
        painter->setBrush(checked ? Glass::colors().action : Glass::tone(QColor("#303e38")));
        painter->drawRoundedRect(badge, 5, 5);
        painter->setPen(checked ? QColor(Qt::white) : Glass::tone(QColor("#b7e0ca")));
        painter->drawText(badge, Qt::AlignCenter, badgeText);
    }
}

bool ProjectItemDelegate::editorEvent(QEvent* event,
                                      QAbstractItemModel* model,
                                      const QStyleOptionViewItem& option,
                                      const QModelIndex& index)
{
    if (!(event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonPress ||
          event->type() == QEvent::MouseButtonDblClick))
        return false;

    auto mouseEvent = (QMouseEvent*)event;

    if (mouseEvent->button() != Qt::LeftButton)
        return false;

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();

    if (!opt.features.testFlag(QStyleOptionViewItem::HasCheckIndicator))
        return false;

    const QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);

    if (!checkboxOpt.rect.contains(mouseEvent->pos().x(), mouseEvent->pos().y()))
        return false;

    // swallow other events
    // (prevents item being selected or double click action triggering)
    if (event->type() != QEvent::MouseButtonRelease)
        return true;

    emit checkboxClicked(index);
    return true;
}

QStyleOptionViewItem ProjectItemDelegate::makeCheckboxStyleOption(const QStyleOptionViewItem& opt, const QStyle* style) const
{
    QStyleOptionViewItem checkboxOpt = opt;

    checkboxOpt.state &= ~(QStyle::State_HasFocus | QStyle::State_On | QStyle::State_Off | QStyle::State_NoChange);

    if (checkboxOpt.checkState == Qt::Checked)
        checkboxOpt.state |= QStyle::State_On;
    else
        checkboxOpt.state |= QStyle::State_Off;

    if (opt.widget && opt.widget->property("glassDiscoveryResults").toBool()) {
        constexpr int size = 16;
        checkboxOpt.rect = QRect(opt.rect.right() - size - 12, opt.rect.center().y() - size / 2, size, size);
        return checkboxOpt;
    }

    QRect checkboxRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &checkboxOpt, opt.widget);
    // 5px is the typical top margin for image
    // we don't want the checkboxes to be all over the place :)
    checkboxOpt.rect = QRect(opt.rect.x() + 5, opt.rect.y() + (opt.rect.height() / 2 - checkboxRect.height() / 2), checkboxRect.width(),
                             checkboxRect.height());

    return checkboxOpt;
}
