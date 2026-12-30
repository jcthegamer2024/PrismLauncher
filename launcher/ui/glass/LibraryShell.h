// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QPersistentModelIndex>
#include <QPixmap>
#include <QWidget>

#include "InstanceCards.h"

class QAbstractItemDelegate;
class QAction;
class BaseInstance;
class InstanceProxyModel;
class InstanceView;
class QLabel;
class QLineEdit;
class QMenu;
class QToolButton;
class QVBoxLayout;

namespace Glass {
struct LibraryActions {
    QAction *add, *accounts, *settings, *folders, *help, *update, *close;
    QAction *launch, *stop, *edit, *folder, *changeIcon, *moreNews;
    QList<QAction*> mainMenu;
    QList<QAction*> instanceMenu;
};

class LibraryShell final : public QWidget {
    Q_OBJECT

   public:
    LibraryShell(InstanceView* view, InstanceProxyModel* model, LibraryActions actions, QWidget* parent);
    void attachView();
    void detachView();
    void setInstance(BaseInstance* instance);
    void setDetailsVisible(bool visible);
    void setNewsVisible(bool visible);
    void attachStatus(QLabel* description, QLabel* playtime);
    void setStatusVisible(bool visible);
    void setNews(const QString& headline, bool available);

   signals:
    void instanceMenuRequested(const QPoint& position);
    void newsRequested();

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    void updateGrid();
    void updateResponsiveLayout();
    void openPressedControl(const QModelIndex& index);
    void updateCount();

    InstanceView* m_view;
    InstanceProxyModel* m_model;
    LibraryActions m_actions;
    InstanceCards* m_cards;
    QAbstractItemDelegate* m_originalDelegate;
    QVBoxLayout* m_shelfLayout;
    QWidget* m_status;
    QWidget *m_headingText, *m_details, *m_panel, *m_emptyDetails, *m_news;
    QLabel *m_instanceName, *m_version, *m_count;
    QLineEdit* m_search;
    QToolButton *m_quickDetails, *m_headline, *m_stop;
    QList<QToolButton*> m_pageButtons;
    QPixmap m_backdrop;
    QPixmap m_previousBackdrop;
    QPixmap m_ambientArtwork;
    QVariantAnimation m_backdropFade;
    quint64 m_artworkKey = 0;
    QColor m_ambientColor = QColor("#534468");
    QPersistentModelIndex m_pressedIndex;
    InstanceCards::Control m_pressedControl = InstanceCards::Control::None;
    bool m_attached = false;
    bool m_compact = false;
    bool m_showDetails = true;
    bool m_hasSelection = false;
};
}
