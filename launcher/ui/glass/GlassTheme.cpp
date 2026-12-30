// SPDX-License-Identifier: GPL-3.0-only
#include "GlassTheme.h"

#include "NativeBackdrop.h"

#include <cmath>

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListView>
#include <QSplitter>
#include <QTextBrowser>
#include <QFile>
#include <QPainter>
#include <QIconEngine>
#include <QBuffer>
#include <QImageReader>
#include <QRegularExpression>
#include <QPixmapCache>
#include <QGraphicsBlurEffect>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QStyleOptionViewItem>
#include <QWidget>
#include <QStyleFactory>
#include <QToolButton>
#include <QVariantAnimation>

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
    if (isLight()) {
        while (luminance(focus) > 0.23)
            focus = mix(focus, Qt::black, 0.1);
    } else {
        while (luminance(focus) < 0.32)
            focus = mix(focus, Qt::white, 0.1);
    }
    const auto darkenForWhiteText = [](QColor color) {
        while (luminance(color) > 0.18)
            color = mix(color, Qt::black, 0.08);
        return color;
    };
    action = darkenForWhiteText(action);
    hover = darkenForWhiteText(hover);
    return { focus, action, hover, mix(tone(QColor("#25262c")), focus, isLight() ? 0.12 : 0.24),
             isLight() ? focus.darker(120) : mix(focus, Qt::white, 0.24) };
}

AccentColors activeColors = makeAccentColors(QColor(DefaultAccent));

class ButtonHighlight final : public QWidget {
   public:
    explicit ButtonHighlight(QToolButton* button) : QWidget(button), m_button(button)
    {
        setObjectName(QStringLiteral("glassButtonHighlight"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
        m_transition.setDuration(120);
        m_transition.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_transition, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            m_strength = value.toReal();
            update();
        });
        connect(button, &QToolButton::toggled, this, [this] { refresh(); });
        connect(button, &QToolButton::pressed, this, [this] { refresh(); });
        connect(button, &QToolButton::released, this, [this] { refresh(); });
        button->installEventFilter(this);
        setGeometry(button->rect());
        show();
        refresh();
    }

   protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        switch (event->type()) {
            case QEvent::Resize:
                setGeometry(m_button->rect());
                break;
            case QEvent::Enter:
                m_hover = true;
                refresh();
                break;
            case QEvent::Leave:
                m_hover = false;
                refresh();
                break;
            case QEvent::EnabledChange:
            case QEvent::StyleChange:
                refresh();
                break;
            default:
                break;
        }
        return false;
    }

    void paintEvent(QPaintEvent*) override
    {
        if (m_strength <= 0)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        auto color = colors().focus;
        color.setAlphaF(m_strength);
        painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(width() * 0.3, height() - 3), QPointF(width() * 0.7, height() - 3));
    }

   private:
    void refresh()
    {
        const qreal target = !m_button->isEnabled() ? 0.0 : m_button->isDown() ? 0.85 :
            m_button->isChecked() ? 0.9 : m_hover ? 0.42 : 0.0;
        m_transition.stop();
        if (animationsEnabled() && isVisible() && m_strength != target) {
            m_transition.setStartValue(m_strength);
            m_transition.setEndValue(target);
            m_transition.start();
        } else {
            m_strength = target;
            update();
        }
    }

    QToolButton* m_button;
    QVariantAnimation m_transition;
    qreal m_strength = 0;
    bool m_hover = false;
};

class Style final : public HintOverrideProxyStyle {
   public:
    using HintOverrideProxyStyle::HintOverrideProxyStyle;

    void polish(QWidget* widget) override
    {
        if (qobject_cast<QDialog*>(widget))
            prepareNativeBackdrop(widget);
        HintOverrideProxyStyle::polish(widget);
        auto* button = qobject_cast<QToolButton*>(widget);
        if (button && button->property("glassButton").toBool() && button->isCheckable()
            && !button->findChild<QWidget*>(QStringLiteral("glassButtonHighlight"), Qt::FindDirectChildrenOnly))
            new ButtonHighlight(button);
    }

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
            painter->setPen(QPen(on || partial ? colors().focus : tone(QColor("#767784"))));
            painter->setBrush(on || partial ? colors().action : tone(QColor("#23242b")));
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

        painter->setPen(QPen(on ? colors().focus : tone(QColor("#666772"))));
        painter->setBrush(on ? colors().action : tone(QColor("#383941")));
        painter->drawRoundedRect(track, 8, 8);
        painter->setPen(Qt::NoPen);
        painter->setBrush(on ? Qt::white : tone(QColor("#c8c7d0")));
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
    return app && app->property("glassApplicationTheme").toBool();
}

bool isLight()
{
    auto* app = APPLICATION_DYN;
    return app && app->property("glassLightTheme").toBool();
}

QColor tone(QColor dark)
{
    if (!isLight())
        return dark;
    const int lightness = dark.lightness();
    // Low values describe surfaces and borders. Higher values describe text and quiet glyphs.
    const int level = lightness < 135 ? qBound(125, 255 - lightness * 2 / 3, 250)
                                      : qBound(32, 245 - lightness, 105);
    return QColor(level, qMin(255, level + 2), qMin(255, level + 8), dark.alpha());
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

QPixmap blurArtwork(const QPixmap& source)
{
    if (source.isNull())
        return {};
    QGraphicsScene scene;
    auto* item = scene.addPixmap(source.scaled(QSize(96, 64), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    auto* effect = new QGraphicsBlurEffect;
    effect->setBlurRadius(28);
    item->setGraphicsEffect(effect);
    QImage image(96, 64, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    scene.render(&painter, QRectF(image.rect()), item->boundingRect());
    painter.end();
    return QPixmap::fromImage(image);
}

const QPixmap& blurredLandscapes()
{
    static const QPixmap blurred = blurArtwork(landscapes());
    return blurred;
}

Effects effects()
{
    auto* app = APPLICATION_DYN;
    const auto value = app && app->settings() ? app->settings()->get("GlassEffects").toString() : QString();
    if (value == QLatin1String("off"))
        return Effects::Off;
    if (value == QLatin1String("reduced"))
        return Effects::Reduced;
    return Effects::Full;
}

bool ambientArtworkEnabled()
{
    auto* app = APPLICATION_DYN;
    return !app || !app->settings() || app->settings()->get("GlassAmbientArtwork").toBool();
}

bool animationsEnabled()
{
#ifdef Q_OS_MACOS
    if (systemReducesMotion())
        return false;
#endif
    auto* app = APPLICATION_DYN;
    return !app || !app->settings() || app->settings()->get("GlassAnimations").toBool();
}

QStyle* Theme::createStyle()
{
    activeColors = makeAccentColors(selectedAccent());
    return new Style(QStyleFactory::create(qtTheme()));
}

namespace {
class IconEngine final : public QIconEngine {
   public:
    IconEngine(QString name, bool onAccent) : m_name(std::move(name)), m_onAccent(onAccent) {}
    QIconEngine* clone() const override { return new IconEngine(m_name, m_onAccent); }
    QString iconName() override { return m_name; }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        const auto iconTheme = QIcon::themeName();
        if (!usesGlassIcons()) {
            const auto themed = QIcon::fromTheme(m_name);
            if (!themed.isNull())
                return themed.pixmap(size, scale, mode, state);
        }
        const bool light = !m_onAccent && (iconTheme == QLatin1String("glass_light")
                                         || (iconTheme != QLatin1String("glass_dark") && isLight()));
        const bool selected = state == QIcon::On || mode == QIcon::Selected || mode == QIcon::Active;
        const auto baseFill = QColor(light ? "#ADB3C1" : "#777984");
        const auto color = selected ? mix(baseFill, colors().focus, 0.68) : QColor();
        const auto path = QStringLiteral(":/icons/glass_%1/scalable/%2.svg").arg(light ? "light" : "dark", m_name);
        if (!QFile::exists(path))
            return QIcon::fromTheme(m_name).pixmap(size, scale, mode, state);
        const auto key = QStringLiteral("%1-%2-%3-%4-%5-%6").arg(path, color.isValid() ? color.name() : QStringLiteral("none")).arg(size.width()).arg(size.height()).arg(scale).arg(mode);
        QPixmap result;
        if (QPixmapCache::find(key, &result))
            return result;

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        auto svg = file.readAll();
        // Change the fill in the SVG before rasterizing. The outline and transparent cutouts keep their own colors.
        if (color.isValid())
            svg.replace(light ? "#ADB3C1" : "#777984", color.name().toLatin1());
        QBuffer source(&svg);
        source.open(QIODevice::ReadOnly);
        QImageReader reader(&source, "svg");
        reader.setScaledSize(size * scale);
        auto image = reader.read();
        if (image.isNull())
            return QIcon(path).pixmap(size, scale, mode, state);
        if (mode == QIcon::Disabled) {
            QImage adjusted(image.size(), QImage::Format_ARGB32_Premultiplied);
            adjusted.fill(Qt::transparent);
            QPainter painter(&adjusted);
            painter.setOpacity(0.45);
            painter.drawImage(0, 0, image);
            painter.end();
            image = adjusted;
        }
        result = QPixmap::fromImage(image);
        result.setDevicePixelRatio(scale);
        QPixmapCache::insert(key, result);
        return result;
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal scale = painter->device()->devicePixelRatioF();
        painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, scale));
    }

   private:
    QString m_name;
    bool m_onAccent;
};
}

bool usesGlassIcons()
{
    const auto theme = QIcon::themeName();
    return theme == QLatin1String("glass_dark") || theme == QLatin1String("glass_light");
}

QIcon icon(const QString& name, bool onAccent)
{
    if (name.isEmpty())
        return {};
    return QIcon(new IconEngine(name, onAccent));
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
    return QCoreApplication::translate("GlassTheme", "Frosted glass with a redesigned instance browser");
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
    const auto mode = effects();
    const bool off = mode == Effects::Off;
    const bool reduced = mode == Effects::Reduced;
    const auto surface = [](const char* hex, int alpha) {
        const auto c = tone(QColor(hex));
        return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
    };
    auto sheet = QString::fromUtf8(file.readAll());
    if (isLight()) {
        static const QRegularExpression hex(QStringLiteral("#[0-9a-fA-F]{6}\\b"));
        const auto original = sheet;
        auto matches = hex.globalMatch(original);
        while (matches.hasNext()) {
            const auto value = matches.next().captured();
            if (value != QLatin1String("#ffffff"))
                sheet.replace(value, tone(QColor(value)).name());
        }
        sheet.replace("glass_dark/scalable/chevron-down", "glass_light/scalable/chevron-down");
        sheet.replace("glass_dark/scalable/check.svg); }\nQToolTip", "glass_light/scalable/check.svg); }\nQToolTip");
        sheet.replace("rgba(230, 228, 245,", "rgba(56, 62, 83,");
        sheet.replace("rgba(220, 218, 235,", "rgba(56, 62, 83,");
    }
    return sheet.replace("@accent", palette.focus.name())
        .replace("@actionHover", palette.hover.name())
        .replace("@action", palette.action.name())
        .replace("@selection", palette.selection.name())
        .replace("@dialogTop", tone(QColor(off ? "#1b1c20" : reduced ? "#22232a" : "#292a35")).name())
        .replace("@nativeTint", surface("#191a1e", reduced ? 205 : 130))
        .replace("@rail", surface("#292a32", off ? 255 : reduced ? 247 : 205))
        .replace("@surface", surface("#353641", off ? 255 : reduced ? 245 : 188))
        .replace("@content", surface("#22232b", off ? 255 : reduced ? 249 : 220));

}

QPalette Theme::colorScheme()
{
    QPalette palette;
    palette.setColor(QPalette::Window, tone(QColor("#191a1e")));
    palette.setColor(QPalette::Base, tone(QColor("#1c1d21")));
    palette.setColor(QPalette::AlternateBase, tone(QColor("#24252a")));
    palette.setColor(QPalette::Button, tone(QColor("#2b2c32")));
    palette.setColor(QPalette::WindowText, tone(QColor("#efedf3")));
    palette.setColor(QPalette::Text, palette.windowText().color());
    palette.setColor(QPalette::ButtonText, palette.windowText().color());
    palette.setColor(QPalette::ToolTipBase, tone(QColor("#28292f")));
    palette.setColor(QPalette::ToolTipText, palette.windowText().color());
    palette.setColor(QPalette::PlaceholderText, tone(QColor("#aaa8b4")));
    palette.setColor(QPalette::Highlight, colors().action);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, colors().link);
    palette.setColor(QPalette::LinkVisited, colors().focus);
    palette = fadeInactive(palette, 0.56, tone(QColor("#222327")));
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        palette.setColor(QPalette::Disabled, role, tone(QColor("#9b98a5")));
    return palette;
}
}
