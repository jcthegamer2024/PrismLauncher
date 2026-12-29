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
inline const QColor Accent("#a477fa");
inline const QColor ActionFill("#7046bb");
bool isActive();
void arrangeDiscovery(QHBoxLayout* toolbar, QLineEdit* search, QComboBox* sort, QSplitter* splitter, QListView* results, QTextBrowser* details);
QIcon icon(const QString& name);
const QPixmap& landscapes();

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
