// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "PageContainer.h"
#include "BuildConfig.h"
#include "PageContainer_p.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStackedLayout>
#include <QStyledItemDelegate>
#include <QToolButton>
#include "ui/glass/GlassTheme.h"
#include <QUrl>
#include <utility>

#include "settings/SettingsObject.h"

#include "ui/widgets/IconLabel.h"

#include "Application.h"
#include "DesktopServices.h"

class PageEntryFilterModel : public QSortFilterProxyModel {
   public:
    explicit PageEntryFilterModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

   protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        const QString pattern = filterRegularExpression().pattern();
        auto* const model = static_cast<PageModel*>(sourceModel());
        auto* const page = model->pages().at(sourceRow);
        if (!page->shouldDisplay()) {
            return false;
        }
        // Regular contents check, then check page-filter.
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
    }
};

PageContainer::PageContainer(BasePageProvider* pageProvider, QString defaultId, QWidget* parent)
    : QWidget(parent), m_proxyModel(new PageEntryFilterModel(this)), m_model(new PageModel(this))
{
    createUI();
    useSidebarStyle(true);

    int counter = 0;
    auto pages = pageProvider->getPages();
    for (auto* page : pages) {
        auto* widget = dynamic_cast<QWidget*>(page);
        widget->setParent(this);
        page->stackIndex = m_pageStack->addWidget(widget);
        page->listIndex = counter;
        page->setParentContainer(this);
        counter++;
    }
    m_model->setPages(pages);

    m_proxyModel->setSourceModel(m_model);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_pageList->setIconSize(QSize(pageIconSize, pageIconSize));
    m_pageList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pageList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_pageList->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    m_pageList->setModel(m_proxyModel);
    connect(m_pageList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &PageContainer::currentChanged);
    m_pageStack->setStackingMode(QStackedLayout::StackOne);
    m_pageList->setFocus();
    selectPage(std::move(defaultId));
}

bool PageContainer::selectPage(QString pageId)
{
    // now find what we want to have selected...
    auto* page = m_model->findPageEntryById(pageId);
    QModelIndex index;
    if (page) {
        index = m_proxyModel->mapFromSource(m_model->index(page->listIndex));
    }
    if (!index.isValid()) {
        index = m_proxyModel->index(0, 0);
    }
    if (index.isValid()) {
        m_pageList->setCurrentIndex(index);
        return true;
    }
    return false;
}

BasePage* PageContainer::getPage(QString pageId)
{
    return m_model->findPageEntryById(pageId);
}

BasePage* PageContainer::selectedPage() const
{
    return m_currentPage;
}

const QList<BasePage*>& PageContainer::getPages() const
{
    return m_model->pages();
}

void PageContainer::refreshContainer()
{
    m_proxyModel->invalidate();
    if (!m_currentPage || !m_currentPage->shouldDisplay()) {
        auto index = m_proxyModel->index(0, 0);
        if (index.isValid()) {
            m_pageList->setCurrentIndex(index);
        } else {
            // FIXME: unhandled corner case: what to do when there's no page to select?
        }
    }
}

void PageContainer::createUI()
{
    m_pageStack = new QStackedLayout;
    m_pageList = new PageView;
    m_pageList->setObjectName(QStringLiteral("pageNavigation"));
    m_header = new QLabel();
    m_header->setObjectName(QStringLiteral("pageTitle"));

    QFont headerLabelFont = m_header->font();
    headerLabelFont.setBold(true);
    const int pointSize = headerLabelFont.pointSize();
    if (pointSize > 0) {
        headerLabelFont.setPointSize(pointSize + 2);
    }
    m_header->setFont(headerLabelFont);

    auto* headerHLayout = new QHBoxLayout;
    headerHLayout->addWidget(m_header);
    headerHLayout->setContentsMargins(0, 6, 0, 0);

    m_pageStack->setContentsMargins(0, 0, 0, 0);
    m_pageStack->addWidget(new QWidget(this));

    m_layout = new QGridLayout;
    m_layout->addLayout(headerHLayout, 0, 1, 1, 1);
    m_layout->addWidget(m_pageList, 0, 0, 4, 1);
    m_layout->addLayout(m_pageStack, 1, 1, 1, 1);
    m_layout->setColumnStretch(1, 4);
    m_layout->setContentsMargins(0, 0, 0, 0);
    setLayout(m_layout);
}

void PageContainer::retranslate()
{
    if (m_currentPage) {
        m_header->setText(m_currentPage->displayName());
    }

    for (auto* page : m_model->pages()) {
        page->retranslate();
    }
}

void PageContainer::addButtons(QWidget* buttons)
{
    m_layout->addWidget(buttons, 3, 1, 1, 2);
}

void PageContainer::addButtons(QLayout* buttons)
{
    m_layout->addLayout(buttons, 3, 1, 1, 2);
}

void PageContainer::useSidebarStyle(bool sidebar)
{
    m_pageList->setProperty("_kde_side_panel_view", sidebar);
}

void PageContainer::hidePageList()
{
    m_pageList->hide();
    if (auto* segments = findChild<QWidget*>(QStringLiteral("pageSegments"), Qt::FindDirectChildrenOnly))
        segments->hide();
}

void PageContainer::useSegmentedNavigation(const QStringList& primaryPages, bool showPageTitle)
{
    m_pageList->hide();
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("pageSegments"));
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(4, 4, 4, 4);
    row->setSpacing(3);

    const auto makeButton = [bar, row] {
        auto* button = new QToolButton(bar);
        button->setProperty("glassButton", true);
        button->setFocusPolicy(Qt::StrongFocus);
        row->addWidget(button);
        return button;
    };
    for (const auto& id : primaryPages) {
        auto* page = getPage(id);
        if (!page)
            continue;
        auto* button = makeButton();
        button->setCheckable(true);
        if (!showPageTitle) {
            const auto icon = page->icon();
            const auto name = icon.name();
            button->setIcon(Glass::usesGlassIcons() && !name.isEmpty() ? Glass::icon(name) : icon);
            button->setIconSize(QSize(16, 16));
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        }
        const auto sync = [button, page](BasePage* selected) {
            button->setVisible(page->shouldDisplay());
            button->setText(page->displayName());
            button->setChecked(selected == page);
        };
        sync(m_currentPage);
        connect(this, &PageContainer::selectedPageChanged, button, [sync](BasePage*, BasePage* selected) { sync(selected); });
        connect(m_proxyModel, &QAbstractItemModel::layoutChanged, button, [this, sync] { sync(m_currentPage); });
        connect(m_proxyModel, &QAbstractItemModel::modelReset, button, [this, sync] { sync(m_currentPage); });
        connect(button, &QToolButton::clicked, this, [this, button, page, id] {
            selectPage(id);
            button->setChecked(m_currentPage == page);
        });
    }

    if (primaryPages.size() < getPages().size()) {
        auto* more = makeButton();
        more->setText(tr("More Pages"));
        more->setCheckable(true);
        more->setChecked(m_currentPage && !primaryPages.contains(m_currentPage->id()));
        more->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(more);
        more->setMenu(menu);
        connect(this, &PageContainer::selectedPageChanged, more, [more, primaryPages](BasePage*, BasePage* selected) {
            more->setChecked(selected && !primaryPages.contains(selected->id()));
        });
        connect(menu, &QMenu::aboutToShow, this, [this, menu, primaryPages] {
            menu->clear();
            for (auto* page : getPages()) {
                const auto id = page->id();
                if (!page->shouldDisplay() || primaryPages.contains(id))
                    continue;
                auto* action = menu->addAction(page->displayName());
                action->setCheckable(true);
                action->setChecked(page == m_currentPage);
                connect(action, &QAction::triggered, this, [this, id] { selectPage(id); });
            }
        });
    }

    auto* header = static_cast<QHBoxLayout*>(m_layout->itemAtPosition(0, 1)->layout());
    header->removeWidget(m_header);
    header->addWidget(bar);
    header->addStretch();
    m_layout->removeItem(m_pageStack);
    m_layout->addWidget(m_header, 1, 1);
    m_header->setVisible(showPageTitle);
    m_layout->addLayout(m_pageStack, 2, 1);
    m_layout->setRowStretch(2, 1);
    m_layout->setContentsMargins(16, 0, 16, 12);
    m_layout->setHorizontalSpacing(0);
    m_layout->setVerticalSpacing(10);
    if (auto* first = row->itemAt(0); first && showPageTitle)
        first->widget()->setFocus();
}

void PageContainer::showPage(int row)
{
    if (m_currentPage) {
        m_currentPage->closed();
        if (m_saveOnPageChange) {
            m_currentPage->apply();
        }
    }
    if (row != -1) {
        m_currentPage = m_model->pages().at(row);
    } else {
        m_currentPage = nullptr;
    }
    if (m_currentPage) {
        m_pageStack->setCurrentIndex(m_currentPage->stackIndex);
        m_header->setText(m_currentPage->displayName());
        m_currentPage->opened();
    } else {
        m_pageStack->setCurrentIndex(0);
        m_header->setText(QString());
    }
}

void PageContainer::help()
{
    if (m_currentPage) {
        QString pageId = m_currentPage->helpPage();
        if (pageId.isEmpty()) {
            return;
        }
        DesktopServices::openUrl(QUrl(BuildConfig.HELP_URL.arg(pageId)));
    }
}

void PageContainer::currentChanged(const QModelIndex& current)
{
    int selectedIndex = current.isValid() ? m_proxyModel->mapToSource(current).row() : -1;

    if (selectedIndex < 0)
        return;
    auto* selected = m_model->pages().at(selectedIndex);
    auto* previous = m_currentPage;

    emit selectedPageChanged(previous, selected);

    showPage(selectedIndex);
}

bool PageContainer::prepareToClose()
{
    if (!m_saveOnPageChange && !saveAll()) {
        return false;
    }
    if (m_currentPage) {
        if (m_saveOnPageChange) {
            // NOTE: we only need to save the current page if we're saving on page change
            m_currentPage->apply();
        }
        m_currentPage->closed();
    }
    return true;
}

bool PageContainer::saveAll()
{
    for (auto* page : m_model->pages()) {
        if (!page->apply()) {
            return false;
        }
    }
    return true;
}

void PageContainer::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QWidget::changeEvent(event);
}
