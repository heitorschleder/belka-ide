#include "theme.h"

#include <QFontDatabase>

namespace belka::theme {

QFont monoFont(int pointSize)
{
    QFont font(QStringLiteral("JetBrains Mono"), pointSize);
    if (!QFontDatabase::families().contains(font.family()))
        font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSize(pointSize);
    font.setStyleHint(QFont::Monospace);
    return font;
}

QFont uiFont(int pointSize)
{
    QFont font(QStringLiteral("Inter"), pointSize);
    if (!QFontDatabase::families().contains(font.family()))
        font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSize(pointSize);
    return font;
}

FontSize fontSize() { return FontSize::Small; }
void setFontSize(FontSize) {}
qreal fontScale() { return 1.0; }
int px(int basePixels) { return basePixels; }

ThemeNotifier* ThemeNotifier::instance()
{
    static ThemeNotifier notifier;
    return &notifier;
}

}
