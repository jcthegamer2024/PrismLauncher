// SPDX-License-Identifier: GPL-3.0-only
#include "LibraryShell.h"

#include "NativeBackdrop.h"

#include <QActionGroup>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "Application.h"
#include "BuildConfig.h"
#include "GlassTheme.h"
#include "InstanceList.h"
#include "icons/IconList.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/instanceview/InstanceProxyModel.h"
#include "ui/instanceview/InstanceView.h"

namespace Glass {
namespace {
QLabel* label(const QString& text, const char* name = "", bool muted = false)
{
    auto* result = new QLabel(text);
    result->setObjectName(QLatin1String(name));
    result->setTextFormat(Qt::PlainText);
    result->setProperty("glassMuted", muted);
    return result;
}

QToolButton* button(const QString& text, const QString& glyph, bool row = false)
{
    auto* result = new QToolButton;
    result->setProperty("glassButton", true);
    result->setProperty("glassRow", row);
    result->setText(text);
    result->setToolTip(text);
    result->setAccessibleName(text);
    if (!glyph.isEmpty())
        result->setIcon(icon(glyph));
    result->setIconSize(QSize(17, 17));
    result->setToolButtonStyle(row ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    result->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    result->setMinimumHeight(34);
    return result;
}

QToolButton* bind(QAction* action, const QString& glyph = {}, QToolButton::ToolButtonPopupMode popup = QToolButton::DelayedPopup,
                  const QString& title = {}, bool primary = false)
{
    auto* result = button({}, {}, true);
    result->setProperty("glassPrimary", primary);
    result->setPopupMode(popup);
    QObject::connect(result, &QToolButton::clicked, action, &QAction::trigger);
    const auto sync = [result, action, glyph, title, popup] {
        const auto actionIcon = action->icon();
        result->setIcon(glyph.isEmpty() || (!usesGlassIcons() && !actionIcon.isNull())
                            ? actionIcon
                            : icon(glyph, result->property("glassPrimary").toBool()));
        result->setText(title.isEmpty() ? action->text() : title);
        result->setToolTip(action->toolTip());
        result->setAccessibleName(title.isEmpty() ? action->iconText() : title);
        result->setCheckable(action->isCheckable());
        result->setChecked(action->isChecked());
        if (popup != QToolButton::DelayedPopup && result->menu() != action->menu())
            result->setMenu(action->menu());
        result->setEnabled(action->isEnabled());
        result->setVisible(action->isVisible());
    };
    QObject::connect(action, &QAction::changed, result, sync);
    sync();
    return result;
}

void rule(QVBoxLayout* layout)
{
    auto* line = new QWidget;
    line->setObjectName(QStringLiteral("glassRule"));
    line->setFixedHeight(1);
    layout->addWidget(line);
}

QMenu* menuFor(QToolButton* button, const QList<QAction*>& actions)
{
    auto* menu = new QMenu(button);
    menu->addActions(actions);
    button->setMenu(menu);
    button->setPopupMode(QToolButton::InstantPopup);
    return menu;
}
}

LibraryShell::LibraryShell(InstanceView* view, InstanceProxyModel* model, LibraryActions actions, QWidget* parent)
    : QWidget(parent), m_view(view), m_model(model), m_actions(std::move(actions)), m_cards(new InstanceCards(this)),
      m_originalDelegate(view->itemDelegate())
{
    m_backdropFade.setDuration(180);
    m_backdropFade.setStartValue(0.0);
    m_backdropFade.setEndValue(1.0);
    m_backdropFade.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_backdropFade, &QVariantAnimation::valueChanged, this, [this] { update(); });
    connect(&m_backdropFade, &QVariantAnimation::finished, this, [this] { m_previousBackdrop = {}; });

    auto* shell = new QHBoxLayout(this);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);

    auto* railWidget = new QWidget;
    railWidget->setAttribute(Qt::WA_StyledBackground);
    railWidget->setObjectName(QStringLiteral("glassRail"));
    railWidget->setFixedWidth(58);
    auto* rail = new QVBoxLayout(railWidget);
    rail->setContentsMargins(8, 12, 8, 8);
    rail->setSpacing(5);

    auto* logo = label({});
    logo->setPixmap(APPLICATION->logo().pixmap(QSize(25, 25), devicePixelRatioF()));
    logo->setToolTip(BuildConfig.LAUNCHER_DISPLAYNAME);
    logo->setAccessibleName(BuildConfig.LAUNCHER_DISPLAYNAME);
    logo->setAlignment(Qt::AlignCenter);
    logo->setFixedHeight(34);
    rail->addWidget(logo);
    rail->addSpacing(6);

    auto* current = button(tr("Instances"), QStringLiteral("home"));
    current->setObjectName(QStringLiteral("glassCurrent"));
    current->setCheckable(true);
    current->setChecked(true);
    connect(current, &QToolButton::clicked, this, [this, current] {
        current->setChecked(true);
        m_view->setFocus();
    });
    auto* folders = bind(m_actions.folders, QStringLiteral("folder"), QToolButton::InstantPopup);
    auto* accounts = bind(m_actions.accounts, QStringLiteral("account"), QToolButton::InstantPopup);
    auto* settings = bind(m_actions.settings, QStringLiteral("settings"));
    auto* help = bind(m_actions.help, QStringLiteral("help"), QToolButton::InstantPopup);
    auto* appMenu = button(tr("Launcher Menu"), QStringLiteral("more"));
    auto* launcherMenu = menuFor(appMenu, m_actions.mainMenu);
    launcherMenu->addSeparator();
    launcherMenu->addAction(m_actions.update);
    if (qgetenv("XDG_CURRENT_DESKTOP") == "gamescope")
        launcherMenu->addAction(m_actions.close);

    rail->addWidget(current);
    rail->addWidget(folders);
    rail->addStretch();
    for (auto* nav : { accounts, settings, help, appMenu })
        rail->addWidget(nav);

    for (auto* nav : { current, folders, accounts, settings, help, appMenu }) {
        nav->setProperty("glassRailButton", true);
        nav->setProperty("glassRow", false);
        nav->setToolButtonStyle(Qt::ToolButtonIconOnly);
        nav->setIconSize(QSize(19, 19));
        nav->setFixedHeight(39);
    }
    shell->addWidget(railWidget);

    auto* body = new QVBoxLayout;
    body->setContentsMargins(17, 13, 14, 5);
    body->setSpacing(10);
    shell->addLayout(body, 1);

    auto* header = new QHBoxLayout;
    header->setSpacing(9);
    m_headingText = label(tr("Instances"), "glassHeading");
    header->addWidget(m_headingText);
    header->addStretch(1);
    m_search = new QLineEdit;
    m_search->setObjectName(QStringLiteral("glassSearch"));
    m_search->setPlaceholderText(tr("Search instances…"));
    m_search->setAccessibleName(tr("Search instances"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_search->setMinimumWidth(100);
    m_search->setMaximumWidth(300);
    m_search->setMinimumHeight(34);
    auto* find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, m_search, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    connect(m_search, &QLineEdit::textChanged, m_model, &InstanceProxyModel::setSearchTerm);
    connect(m_search, &QLineEdit::textChanged, this, &LibraryShell::updateCount);
    header->addWidget(m_search, 2);

    auto* add = bind(m_actions.add, QStringLiteral("plus"), QToolButton::DelayedPopup, tr("New Instance"), true);
    header->addWidget(add);
    auto* grid = button(tr("Card view"), QStringLiteral("grid"));
    auto* list = button(tr("List view"), QStringLiteral("list"));
    auto* segment = new QWidget;
    segment->setObjectName(QStringLiteral("glassSegments"));
    segment->setAttribute(Qt::WA_StyledBackground);
    auto* segments = new QHBoxLayout(segment);
    segments->setContentsMargins(2, 2, 2, 2);
    segments->setSpacing(1);
    auto* modes = new QActionGroup(this);
    for (auto* mode : { grid, list }) {
        auto* action = new QAction(mode->icon(), mode->toolTip(), modes);
        action->setCheckable(true);
        mode->setDefaultAction(action);
        mode->setToolButtonStyle(Qt::ToolButtonIconOnly);
        mode->setFixedSize(33, 30);
        segments->addWidget(mode);
    }
    header->addWidget(segment);
    grid->defaultAction()->setChecked(true);
    connect(modes, &QActionGroup::triggered, this, [this, list](QAction* action) {
        m_compact = action == list->defaultAction();
        updateGrid();
    });
    m_quickDetails = button(tr("Instance actions"), QStringLiteral("more"));
    m_quickDetails->setObjectName(QStringLiteral("glassQuickActions"));
    header->addWidget(m_quickDetails);
    body->addLayout(header);

    auto* content = new QHBoxLayout;
    content->setSpacing(16);
    body->addLayout(content, 1);
    auto* shelf = new QWidget;
    shelf->setObjectName(QStringLiteral("glassShelf"));
    shelf->setAttribute(Qt::WA_StyledBackground);
    m_shelfLayout = new QVBoxLayout(shelf);
    m_shelfLayout->setContentsMargins(0, 0, 0, 0);
    content->addWidget(shelf, 1);

    auto* scroll = new QScrollArea;
    scroll->setObjectName(QStringLiteral("glassDetailsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(235);
    m_details = scroll;
    auto* panel = new QWidget;
    m_panel = panel;
    panel->setObjectName(QStringLiteral("glassDetails"));
    panel->setAttribute(Qt::WA_StyledBackground);
    auto* details = new QVBoxLayout(panel);
    details->setContentsMargins(13, 13, 13, 12);
    details->setSpacing(3);
    auto* identity = new QHBoxLayout;
    auto* changeIcon = bind(m_actions.changeIcon);
    changeIcon->setObjectName(QStringLiteral("glassInstanceIcon"));
    changeIcon->setToolButtonStyle(Qt::ToolButtonIconOnly);
    changeIcon->setIconSize(QSize(29, 29));
    changeIcon->setFixedSize(42, 42);
    identity->addWidget(changeIcon);

    auto* identityText = new QVBoxLayout;
    identityText->setSpacing(2);
    m_instanceName = label({}, "glassInstanceName");
    m_version = label({}, "glassInstanceVersion", true);
    for (auto* field : { m_instanceName, m_version }) {
        field->setWordWrap(true);
        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        identityText->addWidget(field);
    }
    identity->addLayout(identityText, 1);
    details->addLayout(identity);
    details->addSpacing(10);
    auto* launch = bind(m_actions.launch, QStringLiteral("play"), QToolButton::MenuButtonPopup, {}, true);
    launch->setMinimumHeight(36);
    details->addWidget(launch);
    m_stop = bind(m_actions.stop);
    details->addWidget(m_stop);
    connect(m_actions.stop, &QAction::changed, m_stop, [this] {
        m_stop->setVisible(m_hasSelection && m_actions.stop->isEnabled());
    });
    details->addSpacing(6);
    rule(details);
    details->addWidget(bind(m_actions.edit, QStringLiteral("edit"), QToolButton::DelayedPopup, tr("Edit Instance")));

    const auto page = [this, details](const QString& title, const QString& symbol, const QString& id) {
        auto* link = button(title, symbol, true);
        details->addWidget(link);
        m_pageButtons.append(link);
        connect(link, &QToolButton::clicked, this, [this, id] {
            auto* base = static_cast<BaseInstance*>(m_view->currentIndex().data(InstanceList::InstancePointerRole).value<void*>());
            auto* instance = dynamic_cast<MinecraftInstance*>(base);
            if (instance && instance->canEdit())
                APPLICATION->showInstanceWindow(instance, id);
        });
        return link;
    };

    const auto management = {
        page(tr("Manage Mods"), QStringLiteral("mods"), QStringLiteral("mods")),
        page(tr("Manage Resource Packs"), QStringLiteral("layers"), QStringLiteral("resourcepacks")),
        page(tr("Manage Shaders"), QStringLiteral("shader"), QStringLiteral("shaderpacks")),
        page(tr("Manage Worlds"), QStringLiteral("world"), QStringLiteral("worlds")),
    };
    details->addSpacing(6);
    rule(details);
    details->addWidget(bind(m_actions.folder, QStringLiteral("folder"), QToolButton::MenuButtonPopup, tr("Open Folder")));
    auto* more = button(tr("More Actions"), QStringLiteral("more"), true);
    auto* moreMenu = menuFor(more, m_actions.instanceMenu);
    auto* quickMenu = menuFor(m_quickDetails, { m_actions.launch, m_actions.stop, m_actions.edit, m_actions.folder });
    for (auto* link : management) {
        auto* action = quickMenu->addAction(link->icon(), link->text(), link, &QToolButton::click);
        connect(quickMenu, &QMenu::aboutToShow, action, [link, action] { action->setEnabled(link->isEnabled()); });
    }
    quickMenu->addSeparator();
    quickMenu->addMenu(moreMenu)->setText(tr("More Actions"));
    details->addWidget(more);

    // Align the panel to the top while keeping every action reachable at short window heights.
    auto* scrolled = new QWidget;
    auto* scrolledLayout = new QVBoxLayout(scrolled);
    scrolledLayout->setContentsMargins(0, 0, 0, 0);
    scrolledLayout->addWidget(panel);
    m_emptyDetails = new QWidget;
    m_emptyDetails->setObjectName(QStringLiteral("glassEmptyDetails"));
    auto* empty = new QVBoxLayout(m_emptyDetails);
    empty->setContentsMargins(15, 14, 15, 14);
    empty->setSpacing(6);
    empty->addWidget(label(tr("Instance details"), "glassInstanceName"));
    auto* hint = label(tr("Select an instance to manage it."), "", true);
    hint->setWordWrap(true);
    empty->addWidget(hint);
    scrolledLayout->addWidget(m_emptyDetails);
    scrolledLayout->addStretch();
    scroll->setWidget(scrolled);
    scroll->viewport()->setAutoFillBackground(false);
    content->addWidget(scroll);

    auto* footerSurface = new QWidget;
    footerSurface->setObjectName(QStringLiteral("glassFooter"));
    auto* footer = new QHBoxLayout(footerSurface);
    footer->setContentsMargins(9, 3, 5, 3);
    footer->setSpacing(8);
    m_count = label({}, "glassCount", true);
    footer->addWidget(m_count);
    m_status = new QWidget;
    auto* status = new QHBoxLayout(m_status);
    status->setContentsMargins(6, 0, 0, 0);
    status->setSpacing(12);
    footer->addWidget(m_status, 2);
    m_news = new QWidget;
    auto* news = new QHBoxLayout(m_news);
    news->setContentsMargins(0, 0, 0, 0);
    news->setSpacing(3);
    m_headline = button({}, QStringLiteral("news"), true);
    m_headline->setObjectName(QStringLiteral("glassHeadline"));
    m_headline->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_headline->setMinimumWidth(130);
    m_headline->setMaximumWidth(430);
    m_headline->setMinimumHeight(27);
    connect(m_headline, &QToolButton::clicked, this, &LibraryShell::newsRequested);
    news->addStretch();
    news->addWidget(m_headline, 1);
    auto* moreNews = bind(m_actions.moreNews, QStringLiteral("more"));
    moreNews->setToolButtonStyle(Qt::ToolButtonIconOnly);
    moreNews->setMinimumHeight(27);
    news->addWidget(moreNews);
    footer->addWidget(m_news, 3);
    body->addWidget(footerSurface);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, &LibraryShell::updateCount);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, &LibraryShell::updateCount);
    connect(m_model, &QAbstractItemModel::modelReset, this, &LibraryShell::updateCount);
    connect(m_model->sourceModel(), &QAbstractItemModel::dataChanged, m_cards, &InstanceCards::clearMetadataCache);
    connect(m_model->sourceModel(), &QAbstractItemModel::modelReset, m_cards, &InstanceCards::clearMetadataCache);
    connect(m_model->sourceModel(), &QAbstractItemModel::rowsRemoved, m_cards, &InstanceCards::clearMetadataCache);
    connect(m_model->sourceModel(), &QAbstractItemModel::rowsInserted, this, &LibraryShell::updateCount);
    connect(m_model->sourceModel(), &QAbstractItemModel::rowsRemoved, this, &LibraryShell::updateCount);
    connect(view, &InstanceView::clicked, this, &LibraryShell::openPressedControl);
    updateCount();
}

void LibraryShell::attachView()
{
    if (m_attached)
        return;
    m_attached = true;
    m_view->setItemDelegate(m_cards);
    updateCount();
    m_view->setMouseTracking(true);
    m_view->viewport()->setMouseTracking(true);
    m_view->viewport()->installEventFilter(this);
    m_view->viewport()->setAutoFillBackground(false);
    m_shelfLayout->addWidget(m_view);
    m_view->show();
    show();
    updateResponsiveLayout();
}

void LibraryShell::detachView()
{
    if (!m_attached)
        return;
    m_attached = false;
    m_pressedIndex = QPersistentModelIndex();
    m_pressedControl = InstanceCards::Control::None;
    m_cards->setHovered({}, m_view->viewport());
    m_view->viewport()->removeEventFilter(this);
    m_view->viewport()->unsetCursor();
    m_search->clear();
    m_shelfLayout->removeWidget(m_view);
    m_view->setItemDelegate(m_originalDelegate);
    m_view->setGridMetrics(100, 5);
    m_view->setProperty("emptyMessage", QVariant());
    m_view->viewport()->setAutoFillBackground(true);
    hide();
}

void LibraryShell::setInstance(BaseInstance* instance)
{
    const auto artwork = instance ? APPLICATION->icons()->getIcon(instance->iconKey()) : QIcon();
    if (m_artworkKey != artwork.cacheKey()) {
        m_artworkKey = artwork.cacheKey();
        m_ambientColor = QColor("#534468");
        const auto image = artwork.pixmap(32, 32).toImage().convertToFormat(QImage::Format_ARGB32);
        qint64 red = 0, green = 0, blue = 0, weight = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const auto pixel = image.pixelColor(x, y);
                const int alpha = pixel.alpha();
                red += pixel.red() * alpha;
                green += pixel.green() * alpha;
                blue += pixel.blue() * alpha;
                weight += alpha;
            }
        }
        if (weight)
            m_ambientColor = QColor(red / weight, green / weight, blue / weight);
        m_ambientArtwork = blurArtwork(QPixmap::fromImage(image));
        m_backdropFade.stop();
        if (ambientArtworkEnabled() && animationsEnabled() && !m_backdrop.isNull()
            && effects() != Effects::Off) {
            m_previousBackdrop = m_backdrop;
            m_backdropFade.start();
        }
        m_backdrop = {};
        update();
    }
    const auto info = instanceInfo(instance);
    m_hasSelection = instance != nullptr;
    m_panel->setVisible(m_hasSelection);
    m_emptyDetails->setVisible(!m_hasSelection);
    m_instanceName->setText(instance ? instance->name() : QString());
    auto description = info.version.isEmpty() ? info.loader : tr("Minecraft %1").arg(info.version);
    if (!info.version.isEmpty() && !info.loader.isEmpty())
        description = tr("%1 · %2").arg(description, info.loader);
    m_version->setText(description);
    m_version->setVisible(!description.isEmpty());
    const auto* minecraft = dynamic_cast<MinecraftInstance*>(instance);
    const bool editable = minecraft && minecraft->canEdit();
    for (auto* page : m_pageButtons)
        page->setEnabled(editable);
    m_stop->setVisible(m_hasSelection && m_actions.stop->isEnabled());
    m_quickDetails->setVisible(m_details->isHidden() && m_hasSelection);
}

void LibraryShell::setDetailsVisible(bool visible)
{
    m_showDetails = visible;
    updateResponsiveLayout();
}

void LibraryShell::setNewsVisible(bool visible)
{
    m_news->setVisible(visible);
}

void LibraryShell::attachStatus(QLabel* description, QLabel* playtime)
{
    m_status->layout()->addWidget(description);
    m_status->layout()->addWidget(playtime);
    description->show();
}

void LibraryShell::setStatusVisible(bool visible)
{
    m_status->setVisible(visible);
}

void LibraryShell::setNews(const QString& headline, bool available)
{
    m_headline->setText(headline);
    m_headline->setToolTip(headline);
    m_headline->setAccessibleName(headline);
    m_headline->setEnabled(available);
}

void LibraryShell::updateCount()
{
    const int shown = m_model->rowCount();
    const int total = m_model->sourceModel()->rowCount();
    const auto count = total == 1 ? tr("1 instance") : tr("%1 instances").arg(total);
    m_count->setText(shown == total ? count : tr("%1 of %2 instances").arg(shown).arg(total));
    if (!m_attached)
        return;
    m_view->setProperty("emptyMessage", m_search->text().isEmpty() ? tr("Add an instance to start playing.") : tr("No matching instances."));
    m_view->viewport()->update();
}

void LibraryShell::updateGrid()
{
    if (!m_attached)
        return;
    const int space = m_compact ? 7 : 10;
    const int available = m_view->width() - 10 - space - m_view->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, m_view);
    constexpr int minimumCardWidth = 234;
    constexpr int maximumCardWidth = 340;
    const int columns = m_compact ? 1 : qBound(1, (available + space) / (minimumCardWidth + space), 4);
    const int slotWidth = qMax(1, (available - (columns - 1) * space) / columns);
    const int width = m_compact ? slotWidth : qMin(maximumCardWidth, slotWidth);
    m_cards->setMetrics(width, m_compact);
    m_view->setGridMetrics(width, space, columns);
}

void LibraryShell::updateResponsiveLayout()
{
    m_headingText->setVisible(width() >= 580);
    const bool showDetails = m_showDetails && width() >= 790;
    m_details->setVisible(showDetails);
    m_quickDetails->setVisible(!showDetails && m_hasSelection);
    updateGrid();
}

bool LibraryShell::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_view->viewport())
        return false;
    switch (event->type()) {
        case QEvent::Resize:
            QTimer::singleShot(0, this, &LibraryShell::updateGrid);
            break;
        case QEvent::MouseMove: {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const auto point = mouse->position().toPoint();
            const auto index = m_view->indexAt(point);
            m_cards->setHovered(index, m_view->viewport());
            const bool overButton = index.isValid() &&
                                    InstanceCards::controlAt(m_view->visualRect(index), point) != InstanceCards::Control::None;
            if (overButton)
                m_view->viewport()->setCursor(Qt::PointingHandCursor);
            else
                m_view->viewport()->unsetCursor();
            break;
        }
        case QEvent::Leave:
            m_view->viewport()->unsetCursor();
            m_cards->setHovered({}, m_view->viewport());
            break;
        case QEvent::MouseButtonPress: {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const auto point = mouse->position().toPoint();
            m_pressedIndex = m_view->indexAt(point);
            m_pressedControl = mouse->button() == Qt::LeftButton && m_pressedIndex.isValid()
                                   ? InstanceCards::controlAt(m_view->visualRect(m_pressedIndex), point)
                                   : InstanceCards::Control::None;
            break;
        }
        case QEvent::MouseButtonRelease: {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const auto point = mouse->position().toPoint();
            if (!m_pressedIndex.isValid() || m_view->indexAt(point) != m_pressedIndex ||
                InstanceCards::controlAt(m_view->visualRect(m_pressedIndex), point) != m_pressedControl)
                m_pressedControl = InstanceCards::Control::None;
            break;
        }
        case QEvent::MouseButtonDblClick:
            if (m_pressedControl != InstanceCards::Control::None)
                return true;
            break;
        default:
            break;
    }
    return false;
}

void LibraryShell::openPressedControl(const QModelIndex& index)
{
    if (index != m_pressedIndex || m_pressedControl == InstanceCards::Control::None)
        return;

    const auto control = m_pressedControl;
    QTimer::singleShot(0, this, [this, index = QPersistentModelIndex(index), control] {
        if (!m_attached || !index.isValid() || index != m_view->currentIndex())
            return;
        if (control == InstanceCards::Control::Launch) {
            if (m_actions.launch->isEnabled())
                m_actions.launch->trigger();
        } else {
            const auto rect = m_view->visualRect(index);
            emit instanceMenuRequested(QPoint(rect.right() - 20, rect.bottom() - 25));
        }
    });
}

void LibraryShell::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_backdropFade.stop();
    m_previousBackdrop = {};
    m_backdrop = {};
    updateResponsiveLayout();
}

void LibraryShell::paintEvent(QPaintEvent*)
{
    if (hasNativeBackdrop(this)) {
        QPainter painter(this);
        const bool reduced = effects() == Effects::Reduced;
        auto tint = tone(QColor("#191a1e"));
        tint.setAlpha(reduced ? 205 : 130);
        painter.fillRect(rect(), tint);
        if (!reduced && ambientArtworkEnabled()) {
            auto color = m_ambientColor;
            color.setAlpha(34);
            QRadialGradient glow(QPointF(width() * 0.78, height() / 3.0), qMax(width(), height()) * 0.72);
            glow.setColorAt(0, color);
            color.setAlpha(0);
            glow.setColorAt(1, color);
            painter.fillRect(rect(), glow);
        }
        return;
    }

    if (m_backdrop.isNull() || m_backdrop.devicePixelRatio() != devicePixelRatioF()) {
        // Render the internal backdrop at low resolution, then smooth it once per size/DPR.
        // Surfaces blend over this shared opaque image, including on platforms without compositing.
        QImage lowRes(QSize(40, 24), QImage::Format_RGB32);
        lowRes.fill(tone(QColor("#191a1e")));
        QPainter ambient(&lowRes);
        const auto mode = effects();
        if (mode == Effects::Full && ambientArtworkEnabled()) {
            ambient.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto& backdrop = m_ambientArtwork.isNull() ? blurredLandscapes() : m_ambientArtwork;
            ambient.setOpacity(isLight() ? 0.13 : 0.25);
            ambient.drawPixmap(lowRes.rect(), backdrop);
            ambient.setOpacity(1);
        }
        if (mode != Effects::Off) {
            auto color = ambientArtworkEnabled() ? m_ambientColor : QColor("#55556a");
            color.setAlpha(mode == Effects::Full ? (isLight() ? 39 : 65) : 25);
            QRadialGradient glow(QPointF(31, 8), 29);
            glow.setColorAt(0, color);
            color.setAlpha(0);
            glow.setColorAt(1, color);
            ambient.fillRect(lowRes.rect(), glow);
        }
        ambient.end();
        m_backdrop = QPixmap::fromImage(lowRes.scaled(size() * devicePixelRatioF(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        m_backdrop.setDevicePixelRatio(devicePixelRatioF());
    }
    QPainter painter(this);
    if (m_backdrop.isNull())
        painter.fillRect(rect(), tone(QColor("#191a1e")));
    else
        painter.drawPixmap(QPoint(0, 0), m_backdrop);
    if (m_backdropFade.state() == QAbstractAnimation::Running && !m_previousBackdrop.isNull()) {
        painter.setOpacity(1.0 - m_backdropFade.currentValue().toReal());
        painter.drawPixmap(QPoint(0, 0), m_previousBackdrop);
    }
}

void LibraryShell::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::StyleChange || event->type() == QEvent::PaletteChange) {
        m_backdropFade.stop();
        m_previousBackdrop = {};
        m_backdrop = {};
        update();
    }
}
}
