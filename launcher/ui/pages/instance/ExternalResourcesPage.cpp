// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2023 Trial97 <alexandru.tripon97@gmail.com>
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

#include "ExternalResourcesPage.h"
#include "ui/MultiDecorationItemDelegate.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui_ExternalResourcesPage.h"

#include "DesktopServices.h"
#include "Json.h"
#include "minecraft/mod/ResourceFolderModel.h"
#include "ui/GuiUtil.h"
#include "ui/glass/GlassTheme.h"

#include <QComboBox>
#include <QHeaderView>
#include <QShortcut>
#include <QHelpEvent>
#include <QSplitter>
#include <QToolTip>
#include <QTextDocument>
#include <QLabel>
#include <QGridLayout>
#include <QToolButton>
#include <QKeyEvent>
#include <QMenu>
#include <QStyledItemDelegate>
#include <algorithm>

namespace {
class ResourceViewFilter final : public ResourceFolderModel::ProxyModel {
   public:
    using ResourceFolderModel::ProxyModel::ProxyModel;

    enum Status { All, Enabled, Disabled, UpdatesLocked };

    void setStatus(Status status)
    {
        m_status = status;
        invalidateFilter();
    }

    bool isFiltering() const { return m_status != All || !filterRegularExpression().pattern().isEmpty(); }

   protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        if (!ProxyModel::filterAcceptsRow(row, parent))
            return false;

        if (m_status == All)
            return true;

        const auto& resource = static_cast<const ResourceFolderModel*>(sourceModel())->at(row);
        if (m_status == UpdatesLocked)
            return resource.lockUpdate();
        return resource.enabled() == (m_status == Enabled);
    }

   private:
    Status m_status = All;
};

class ResourceRowDelegate final : public MultiDecorationItemDelegate {
   public:
    using MultiDecorationItemDelegate::MultiDecorationItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        auto size = MultiDecorationItemDelegate::sizeHint(option, index);
        size.setHeight(qMax(34, size.height() + 6));
        return size;
    }

    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index) override
    {
        if (!event || !view || !index.isValid() || event->type() != QEvent::ToolTip)
            return MultiDecorationItemDelegate::helpEvent(event, view, option, index);

        if (index.column() == ResourceFolderModel::NameColumn)
            return MultiDecorationItemDelegate::helpEvent(event, view, option, index);

        auto item = option;
        initStyleOption(&item, index);
        const QRect available = view->style()->subElementRect(QStyle::SE_ItemViewItemText, &item, view);
        const bool locked = index.column() == ResourceFolderModel::VersionColumn &&
                            !index.data(Qt::DecorationRole).value<QIcon>().isNull();
        if (!locked && (item.text.isEmpty() || item.fontMetrics.horizontalAdvance(item.text) <= available.width()))
            return MultiDecorationItemDelegate::helpEvent(event, view, option, index);

        const auto text = locked ? item.text + QStringLiteral("\n") + ExternalResourcesPage::tr("Updates locked") : item.text;
        QToolTip::showText(event->globalPos(), Qt::convertFromPlainText(text), view, option.rect);
        return true;
    }
};
}

ExternalResourcesPage::ExternalResourcesPage(MinecraftInstance* instance, ResourceFolderModel* model, QWidget* parent)
    : QMainWindow(parent)
    , m_instance(instance)
    , m_ui(new Ui::ExternalResourcesPage)
    , m_model(model)
    , m_filterModel(new ResourceViewFilter(this))
{
    m_ui->setupUi(this);

    m_ui->actionsToolbar->insertSpacer(m_ui->actionViewFolder);

    m_filterModel->setDynamicSortFilter(true);
    m_filterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_filterModel->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_filterModel->setSourceModel(m_model);
    m_filterModel->setFilterKeyColumn(-1);
    m_ui->treeView->setModel(m_filterModel);

    if (Glass::isActive()) {
        m_ui->treeView->setProperty("glassResourceList", true);
        m_ui->treeView->setMouseTracking(true);
        m_ui->treeView->setItemDelegate(new ResourceRowDelegate(this));
    } else {
        m_ui->treeView->setItemDelegate(new MultiDecorationItemDelegate(this));
    }
    // must come after setModel
    const auto& resizeModes = m_model->columnResizeModes();
    for (int i = 0; i < resizeModes.count(); ++i) {
        m_ui->treeView->header()->setSectionResizeMode(i, resizeModes[i]);
    }

    m_ui->treeView->installEventFilter(this);
    m_ui->treeView->sortByColumn(1, Qt::AscendingOrder);
    m_ui->treeView->setContextMenuPolicy(Qt::CustomContextMenu);

    // The default function names by Qt are pretty ugly, so let's just connect the actions manually,
    // to make it easier to read :)
    connect(m_ui->actionAddItem, &QAction::triggered, this, &ExternalResourcesPage::addItem);
    connect(m_ui->actionRemoveItem, &QAction::triggered, this, &ExternalResourcesPage::removeItem);
    connect(m_ui->actionEnableItem, &QAction::triggered, this, &ExternalResourcesPage::enableItem);
    connect(m_ui->actionDisableItem, &QAction::triggered, this, &ExternalResourcesPage::disableItem);
    connect(m_ui->actionViewHomepage, &QAction::triggered, this, &ExternalResourcesPage::viewHomepage);
    connect(m_ui->actionViewConfigs, &QAction::triggered, this, &ExternalResourcesPage::viewConfigs);
    connect(m_ui->actionViewFolder, &QAction::triggered, this, &ExternalResourcesPage::viewFolder);

    connect(m_ui->treeView, &QWidget::customContextMenuRequested, this, &ExternalResourcesPage::showContextMenu);
    connect(m_ui->treeView, &QAbstractItemView::activated, this, &ExternalResourcesPage::itemActivated);

    connect(m_ui->actionLockUpdates, &QAction::triggered, this, &ExternalResourcesPage::lockUpdates);
    connect(m_ui->actionUnlockUpdates, &QAction::triggered, this, &ExternalResourcesPage::unlockUpdates);

    auto* selectionModel = m_ui->treeView->selectionModel();

    connect(selectionModel, &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
        if (!current.isValid()) {
            m_ui->frame->clear();
            return;
        }

        updateFrame(current);
    });

    connect(selectionModel, &QItemSelectionModel::selectionChanged, this, &ExternalResourcesPage::updateCounts);
    connect(model, &ResourceFolderModel::updateFinished, this, &ExternalResourcesPage::updateCounts);
    connect(model, &ResourceFolderModel::parseFinished, this, &ExternalResourcesPage::updateCounts);
    updateCounts();

    connect(selectionModel, &QItemSelectionModel::selectionChanged, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::rowsInserted, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::rowsRemoved, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::dataChanged, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::iconChanged, this, [this, selectionModel](int row) {
        const int currentRow = m_filterModel->mapToSource(selectionModel->currentIndex()).row();
        if (row == currentRow) {
            updateFrame(selectionModel->currentIndex());
        }
    });
    connect(m_model, &ResourceFolderModel::sizeHintChanged, m_ui->treeView->itemDelegate(),
            [this] { m_ui->treeView->itemDelegate()->sizeHintChanged(QModelIndex()); });

    auto* viewHeader = m_ui->treeView->header();
    viewHeader->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(viewHeader, &QHeaderView::customContextMenuRequested, this, &ExternalResourcesPage::showHeaderContextMenu);

    resizeEnabledColumn();

    if (Glass::isActive()) {
        auto* header = m_ui->treeView->header();
        header->moveSection(header->visualIndex(ResourceFolderModel::ActiveColumn), header->count() - 1);
        for (const auto column : { ResourceFolderModel::VersionColumn, ResourceFolderModel::DateColumn }) {
            if (header->sectionResizeMode(column) == QHeaderView::Interactive)
                header->resizeSection(column, qMax(138, header->sectionSize(column)));
        }
    }
    m_model->loadColumns(m_ui->treeView);
    connect(m_ui->filterEdit, &QLineEdit::textChanged, this, &ExternalResourcesPage::filterTextChanged);
    updateActions();
}

void ExternalResourcesPage::showEvent(QShowEvent* event)
{
    if (!m_listSurface && Glass::isActive())
        setupContentToolbar();
    QMainWindow::showEvent(event);
}

void ExternalResourcesPage::setupContentToolbar()
{
    auto* grid = m_ui->gridLayout;
    grid->setVerticalSpacing(8);
    grid->removeWidget(m_ui->filterEdit);
    grid->removeWidget(m_ui->counts);
    grid->removeWidget(m_ui->treeView);
    grid->removeWidget(m_ui->frame);

    auto* toolbar = new QHBoxLayout;
    toolbar->setSpacing(6);
    const auto makeButton = [this](const QString& iconName) {
        auto* button = new QToolButton(m_ui->centralwidget);
        button->setProperty("glassButton", true);
        button->setProperty("glassToolbarButton", true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIconSize(QSize(16, 16));
        if (!iconName.isEmpty())
            button->setIcon(Glass::icon(iconName));
        return button;
    };

    m_ui->filterEdit->setClearButtonEnabled(true);
    m_ui->filterEdit->setAccessibleName(tr("Search"));
    m_ui->filterEdit->addAction(Glass::icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    toolbar->addWidget(m_ui->filterEdit, 1);
    auto* find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, m_ui->filterEdit, [this] {
        m_ui->filterEdit->setFocus();
        m_ui->filterEdit->selectAll();
    });

    auto* actionMenu = m_ui->actionsToolbar->createContextMenu(this, tr("Actions"));
    auto* status = new QComboBox(m_ui->centralwidget);
    status->setObjectName(QStringLiteral("glassResourceStatus"));
    status->setAccessibleName(tr("Filter by status"));
    status->addItem(tr("All items"), ResourceViewFilter::All);
    status->addItem(tr("Enabled"), ResourceViewFilter::Enabled);
    status->addItem(tr("Disabled"), ResourceViewFilter::Disabled);
    if (actionMenu->actions().contains(m_ui->actionUnlockUpdates))
        status->addItem(tr("Updates locked"), ResourceViewFilter::UpdatesLocked);
    connect(status, &QComboBox::currentIndexChanged, this, [this, status] {
        static_cast<ResourceViewFilter*>(m_filterModel)->setStatus(static_cast<ResourceViewFilter::Status>(status->currentData().toInt()));
        updateCounts();
        updateEmptyState();
    });
    toolbar->addWidget(status);
    const auto addActionButton = [&](QHBoxLayout* layout, QAction* action, const QString& iconName, bool primary = false) {
        if (!actionMenu->actions().contains(action))
            return;
        auto* button = makeButton({});
        button->setDefaultAction(action);
        if (!iconName.isEmpty())
            button->setIcon(Glass::icon(iconName));
        if (action->menu()) {
            button->setPopupMode(QToolButton::MenuButtonPopup);
            button->setProperty("glassSplitButton", true);
        }
        button->setProperty("glassPrimary", primary);
        layout->addWidget(button);
        actionMenu->removeAction(action);
    };
    addActionButton(toolbar, m_ui->actionAddItem, QStringLiteral("folder"));
    addActionButton(toolbar, m_ui->actionDownloadItem, QStringLiteral("plus"), true);

    auto* controls = new QHBoxLayout;
    controls->setSpacing(6);
    m_ui->counts->setProperty("glassMuted", true);
    controls->addWidget(m_ui->counts);
    controls->addStretch();
    auto* selection = makeButton(QStringLiteral("list"));
    selection->setText(tr("Selection"));
    selection->setPopupMode(QToolButton::InstantPopup);
    selection->setProperty("glassOverflowButton", true);
    auto* selectionMenu = new QMenu(selection);
    selectionMenu->addActions({ m_ui->actionEnableItem, m_ui->actionDisableItem, m_ui->actionRemoveItem });
    selection->setMenu(selectionMenu);
    auto* selectedItems = m_ui->treeView->selectionModel();
    selection->setEnabled(selectedItems->hasSelection());
    connect(selectedItems, &QItemSelectionModel::selectionChanged, selection, [selection, selectedItems] {
        selection->setEnabled(selectedItems->hasSelection());
    });
    controls->addWidget(selection);
    auto* columns = makeButton(QStringLiteral("list"));
    columns->setText(tr("Columns"));
    connect(columns, &QToolButton::clicked, this, [this, columns] {
        auto* menu = m_model->createHeaderContextMenu(m_ui->treeView);
        menu->exec(columns->mapToGlobal(QPoint(0, columns->height())));
        menu->deleteLater();
    });
    controls->addWidget(columns);
    auto* more = makeButton(QStringLiteral("more"));
    more->setText(tr("Actions"));
    more->setPopupMode(QToolButton::InstantPopup);
    more->setProperty("glassOverflowButton", true);
    more->setMenu(actionMenu);
    // Update options stay in the toolbar, with their original split-button menu.
    addActionButton(controls, m_ui->actionUpdateItem, {});
    controls->addWidget(more);

    m_listSurface = new QWidget(m_ui->centralwidget);
    m_listSurface->setObjectName(QStringLiteral("glassResourceSurface"));
    auto* surface = new QVBoxLayout(m_listSurface);
    surface->setContentsMargins(1, 1, 1, 1);
    surface->addWidget(m_ui->treeView);
    m_ui->treeView->setFrameShape(QFrame::NoFrame);
    auto* empty = new QWidget(m_ui->treeView->viewport());
    auto* emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(20, 20, 20, 20);
    emptyLayout->addStretch();
    auto* icon = new QLabel(empty);
    icon->setPixmap(Glass::icon(QStringLiteral("layers")).pixmap(QSize(28, 28), devicePixelRatioF()));
    emptyLayout->addWidget(icon, 0, Qt::AlignHCenter);
    m_emptyTitle = new QLabel(empty);
    m_emptyTitle->setObjectName(QStringLiteral("glassEmptyTitle"));
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyHint = new QLabel(empty);
    m_emptyHint->setProperty("glassMuted", true);
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setWordWrap(true);
    emptyLayout->addWidget(m_emptyTitle);
    emptyLayout->addWidget(m_emptyHint);
    emptyLayout->addStretch();
    auto* overlay = new QGridLayout(m_ui->treeView->viewport());
    overlay->setContentsMargins(0, 0, 0, 0);
    empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    overlay->addWidget(empty);
    empty->setObjectName(QStringLiteral("glassResourceEmpty"));

    grid->addLayout(toolbar, 0, 0);
    grid->addLayout(controls, 1, 0);
    auto* split = new QSplitter(Qt::Vertical, m_ui->centralwidget);
    split->setChildrenCollapsible(false);
    split->setHandleWidth(9);
    split->setProperty("glassDiscovery", true);
    split->addWidget(m_listSurface);
    m_ui->frame->setResourceDetailsStyle();
    split->addWidget(m_ui->frame);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 0);
    split->setSizes({ 420, 120 });
    grid->addWidget(split, 2, 0);
    grid->setRowStretch(2, 1);
    m_ui->actionsToolbar->hide();

    connect(m_filterModel, &QAbstractItemModel::rowsInserted, this, &ExternalResourcesPage::updateCounts);
    connect(m_filterModel, &QAbstractItemModel::rowsRemoved, this, &ExternalResourcesPage::updateCounts);
    connect(m_filterModel, &QAbstractItemModel::rowsInserted, this, &ExternalResourcesPage::updateEmptyState);
    connect(m_filterModel, &QAbstractItemModel::rowsRemoved, this, &ExternalResourcesPage::updateEmptyState);
    connect(m_filterModel, &QAbstractItemModel::modelReset, this, &ExternalResourcesPage::updateEmptyState);
    updateEmptyState();
}

void ExternalResourcesPage::updateEmptyState()
{
    if (!m_listSurface)
        return;
    const bool searching = static_cast<ResourceViewFilter*>(m_filterModel)->isFiltering();
    m_emptyTitle->setText(searching ? tr("No matching items") : tr("Nothing installed yet"));
    m_emptyHint->setText(searching ? tr("Change the search or status filter.") : tr("Add a file to get started."));
    m_emptyTitle->parentWidget()->setVisible(m_filterModel->rowCount() == 0);
}

ExternalResourcesPage::~ExternalResourcesPage()
{
    delete m_ui;
}

QMenu* ExternalResourcesPage::createPopupMenu()
{
    QMenu* filteredMenu = QMainWindow::createPopupMenu();
    filteredMenu->removeAction(m_ui->actionsToolbar->toggleViewAction());
    return filteredMenu;
}

void ExternalResourcesPage::showContextMenu(const QPoint& pos)
{
    auto* menu = m_ui->actionsToolbar->createContextMenu(this, tr("Context menu"));
    menu->exec(m_ui->treeView->viewport()->mapToGlobal(pos));
    menu->deleteLater();
    delete menu;
}

void ExternalResourcesPage::showHeaderContextMenu(const QPoint& pos)
{
    auto* menu = m_model->createHeaderContextMenu(m_ui->treeView);
    menu->exec(m_ui->treeView->header()->mapToGlobal(pos));
    menu->deleteLater();
}

void ExternalResourcesPage::openedImpl()
{
    m_model->startWatching();
}

void ExternalResourcesPage::closedImpl()
{
    m_model->stopWatching();
}

void ExternalResourcesPage::retranslate()
{
    m_ui->retranslateUi(this);
    updateEmptyState();
    updateCounts();
}

void ExternalResourcesPage::itemActivated(const QModelIndex& /*unused*/)
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::TOGGLE);
}

void ExternalResourcesPage::filterTextChanged(const QString& newContents)
{
    m_viewFilter = newContents;
    m_filterModel->setFilterRegularExpression(m_viewFilter);
    updateEmptyState();
    updateCounts();
}

bool ExternalResourcesPage::apply()
{
    m_model->saveColumns(m_ui->treeView);
    return true;
}

bool ExternalResourcesPage::shouldDisplay() const
{
    return true;
}

bool ExternalResourcesPage::listFilter(QKeyEvent* keyEvent)
{
    switch (keyEvent->key()) {
        case Qt::Key_Delete:
            removeItem();
            return true;
        case Qt::Key_Plus:
            addItem();
            return true;
        default:
            break;
    }
    return QWidget::eventFilter(m_ui->treeView, keyEvent);
}

bool ExternalResourcesPage::event(QEvent* ev)
{
    if (ev->type() == QEvent::StyleChange) {
        // NOTE: style can change minimum size
        resizeEnabledColumn();
    }
    return QMainWindow::event(ev);
}

bool ExternalResourcesPage::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() != QEvent::KeyPress) {
        return QWidget::eventFilter(obj, ev);
    }

    auto* keyEvent = static_cast<QKeyEvent*>(ev);
    if (obj == m_ui->treeView) {
        return listFilter(keyEvent);
    }

    return QWidget::eventFilter(obj, ev);
}

void ExternalResourcesPage::addItem()
{
    auto list = GuiUtil::browseForFiles(
        helpPage(), tr("Select %1", "Select whatever type of files the page contains. Example: 'Loader Mods'").arg(displayName()),
        m_fileSelectionFilter.arg(displayName()), APPLICATION->settings()->get("CentralModsDir").toString(), this->parentWidget());

    if (!list.isEmpty()) {
        for (const auto& filename : list) {
            m_model->installResource(filename);
        }
    }
}

void ExternalResourcesPage::removeItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());

    int count = 0;
    bool folder = false;
    for (auto& i : selection.indexes()) {
        if (i.column() == 0) {
            count++;

            // if a folder is selected, show the confirmation dialog
            if (m_model->at(i.row()).fileinfo().isDir()) {
                folder = true;
            }
        }
    }

    QString text;
    bool multiple = count > 1;

    if (multiple) {
        text = tr("You are about to remove %n items.\n"
                  "These items will be sent to your %1 if possible - if not they will be permanently gone!\n\n"
                  "Are you sure?",
                  "", count)
                   .arg(GuiUtil::trashName());
    } else if (folder) {
        text = tr("You are about to remove the folder \"%1\".\n"
                  "This folder will be sent to your %2 if possible - if not it will be permanently gone!\n\n"
                  "Are you sure?")
                   .arg(m_model->at(selection.indexes().at(0).row()).fileinfo().fileName())
                   .arg(GuiUtil::trashName());
    }

    if (!text.isEmpty()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Removal"), text, QMessageBox::Warning,
                                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    removeItems(selection);
}

void ExternalResourcesPage::removeItems(const QItemSelection& selection)
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Delete"),
                                                     tr("If you remove this resource while the game is running it may crash your game.\n"
                                                        "Are you sure you want to do this?"),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }
    m_model->deleteResources(selection.indexes());
}

void ExternalResourcesPage::enableItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::ENABLE);
}

void ExternalResourcesPage::disableItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::DISABLE);
}

void ExternalResourcesPage::viewHomepage()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    for (auto* resource : m_model->selectedResources(selection)) {
        auto url = resource->homepage();
        if (!url.isEmpty()) {
            DesktopServices::openUrl(url);
        }
    }
}

void ExternalResourcesPage::viewConfigs()
{
    DesktopServices::openPath(m_instance->instanceConfigFolder(), true);
}

void ExternalResourcesPage::viewFolder()
{
    DesktopServices::openPath(m_model->dir().absolutePath(), true);
}

void ExternalResourcesPage::updateActions()
{
    const bool hasSelection = m_ui->treeView->selectionModel()->hasSelection();
    const QModelIndexList selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    const QList<Resource*> selectedResources = m_model->selectedResources(selection);
    const bool hasUpdatesUnlocked = hasSelection && std::ranges::any_of(selectedResources, [](Resource* resource) {
                                        return resource->metadata() && !resource->lockUpdate();
                                    });
    const bool hasUpdatesLocked = hasSelection && std::ranges::any_of(selectedResources, [](Resource* resource) {
                                      return resource->metadata() && resource->lockUpdate();
                                  });
    const bool allSelectedUpdatesLocked =
        hasSelection && std::ranges::all_of(selectedResources, [](Resource* resource) { return resource->lockUpdate(); });

    m_ui->actionUpdateItem->setEnabled(!m_model->empty() && !allSelectedUpdatesLocked);
    m_ui->actionResetItemMetadata->setEnabled(hasSelection);

    m_ui->actionChangeVersion->setEnabled(selectedResources.size() == 1 && selectedResources[0]->metadata() != nullptr);

    m_ui->actionRemoveItem->setEnabled(hasSelection);
    m_ui->actionEnableItem->setEnabled(hasSelection);
    m_ui->actionDisableItem->setEnabled(hasSelection);

    m_ui->actionViewHomepage->setEnabled(hasSelection && std::any_of(selectedResources.begin(), selectedResources.end(),
                                                                     [](Resource* resource) { return !resource->homepage().isEmpty(); }));

    m_ui->actionLockUpdates->setEnabled(hasUpdatesUnlocked);
    m_ui->actionUnlockUpdates->setEnabled(hasUpdatesLocked);
    m_ui->actionExportMetadata->setEnabled(!m_model->empty());
}

void ExternalResourcesPage::updateFrame(const QModelIndex& current)
{
    auto sourceCurrent = m_filterModel->mapToSource(current);
    int row = sourceCurrent.row();
    const Resource& resource = m_model->at(row);
    m_ui->frame->updateWithResource(resource);
}

void ExternalResourcesPage::lockUpdates()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setUpdateLock(selection.indexes(), EnableAction::ENABLE);
    updateActions();
}

void ExternalResourcesPage::unlockUpdates()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setUpdateLock(selection.indexes(), EnableAction::DISABLE);
    updateActions();
}

void ExternalResourcesPage::updateCounts()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    if (const auto selectedCount = std::count_if(selection.cbegin(), selection.cend(), [](auto v) { return v.column() == 0; });
        selectedCount > 1) {
        m_ui->counts->setText(tr("%n items selected", "", static_cast<int>(selectedCount)));
        return;
    }

    if (static_cast<ResourceViewFilter*>(m_filterModel)->isFiltering()) {
        m_ui->counts->setText(tr("%n search results", "", m_filterModel->rowCount()));
        return;
    }

    const auto resources = m_model->allResources();
    const auto enabledCount = std::ranges::count_if(resources, [](Resource* res) { return res->enabled(); });

    if (resources.count() == enabledCount) {
        m_ui->counts->setText(tr("%1 installed and enabled").arg(resources.count()));
    } else {
        m_ui->counts->setText(tr("%1 installed, %2 enabled").arg(resources.count()).arg(enabledCount));
    }
}

void ExternalResourcesPage::resizeEnabledColumn()
{
    auto* style = m_ui->treeView->style() != nullptr ? m_ui->treeView->style() : QApplication::style();

    int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin) * 2;

    QStyleOptionViewItem styleOpt;
    styleOpt.initFrom(m_ui->treeView);
    styleOpt.rect = QRect(0, 0, m_ui->treeView->header()->minimumSectionSize(), 0);
    styleOpt.features |= QStyleOptionViewItem::HasCheckIndicator;
    QRect checkBoxRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &styleOpt, m_ui->treeView);

    m_ui->treeView->header()->resizeSection(0, qMax(40, checkBoxRect.x() + checkBoxRect.width() + margin));
}
