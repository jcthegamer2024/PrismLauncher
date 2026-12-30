// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>

#include "ui/themes/DarkTheme.h"

class QComboBox;
class QHBoxLayout;
class QLineEdit;
class QListView;
class QSplitter;
class QTextBrowser;

namespace Glass {
inline constexpr auto ThemeId = "glass";
inline constexpr auto AccentSetting = "GlassAccent";
inline constexpr auto DefaultAccent = "#a477fa";

struct AccentColors {
    QColor focus;
    QColor action;
    QColor hover;
    QColor selection;
    QColor link;
};

QColor selectedAccent();
const AccentColors& colors();
bool isActive();
bool isLight();
QColor tone(QColor dark);
void arrangeDiscovery(QHBoxLayout* toolbar, QLineEdit* search, QComboBox* sort, QSplitter* splitter, QListView* results, QTextBrowser* details);
bool usesGlassIcons();
QIcon icon(const QString& name, bool onAccent = false);
const QPixmap& landscapes();
QPixmap blurArtwork(const QPixmap& source);
const QPixmap& blurredLandscapes();
enum class Effects { Off, Reduced, Full };
Effects effects();
bool ambientArtworkEnabled();
bool animationsEnabled();
#ifdef Q_OS_MACOS
bool systemReducesMotion();
#endif

class Theme final : public DarkTheme {
   public:
    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;

   protected:
    QStyle* createStyle() override;
};
}
