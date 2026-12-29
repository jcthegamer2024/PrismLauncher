// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QCache>
#include <QPersistentModelIndex>
#include <QVariantAnimation>

#include "ui/instanceview/InstanceDelegate.h"

class BaseInstance;

namespace Glass {
struct InstanceInfo {
    QString version;
    QString loader;
};

InstanceInfo instanceInfo(const BaseInstance* instance);

class InstanceCards final : public ListViewDelegate {
   public:
    enum class Control { None, Launch, Menu };

    explicit InstanceCards(QObject* parent);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override;
    void setMetrics(int width, bool compact);
    void clearMetadataCache();
    void setHovered(const QModelIndex& index, QWidget* viewport);
    static Control controlAt(const QRect& rect, const QPoint& point);

   private:
    int m_width = 280;
    bool m_compact = false;
    QPersistentModelIndex m_hovered;
    QVariantAnimation m_hover;
    mutable QCache<QString, InstanceInfo> m_metadata{ 200 };
};
}
