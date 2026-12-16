#include "theme.h"

#include <QFontDatabase>
#include <QSettings>

#include <algorithm>

namespace belka::theme {

namespace {

constexpr qreal kMediumScale = 1.15;
constexpr qreal kLargeScale = 1.3;

FontSize loadFontSize()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    const int stored = settings.value(QStringLiteral("appearance/fontSize"), 0).toInt();
    return static_cast<FontSize>(std::clamp(stored, 0, 2));
}

FontSize& currentFontSize()
{
    static FontSize size = loadFontSize();
    return size;
}

}

void loadBundledFonts()
{
    const char* const files[] {
        "JetBrainsMono-Regular.ttf", "JetBrainsMono-Bold.ttf", "JetBrainsMono-Italic.ttf",
        "JetBrainsMono-BoldItalic.ttf", "Inter-Regular.ttf", "Inter-Medium.ttf",
        "Inter-SemiBold.ttf", "Inter-Bold.ttf",
    };
    for (const char* file : files)
        QFontDatabase::addApplicationFont(QStringLiteral(":/belka/fonts/") + QLatin1String(file));
}

QFont monoFont(int pointSize)
{
    QFont font(QStringLiteral("JetBrains Mono"), qRound(pointSize * fontScale()));
    if (!QFontDatabase::families().contains(font.family()))
        font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSize(qRound(pointSize * fontScale()));
    font.setStyleHint(QFont::Monospace);
    return font;
}

QFont uiFont(int pointSize)
{
    QFont font(QStringLiteral("Inter"), qRound(pointSize * fontScale()));
    if (!QFontDatabase::families().contains(font.family()))
        font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSize(qRound(pointSize * fontScale()));
    return font;
}

FontSize fontSize()
{
    return currentFontSize();
}

void setFontSize(FontSize size)
{
    if (currentFontSize() == size)
        return;
    currentFontSize() = size;
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.setValue(QStringLiteral("appearance/fontSize"), static_cast<int>(size));
    emit ThemeNotifier::instance()->fontSizeChanged();
}

qreal fontScale()
{
    switch (currentFontSize()) {
    case FontSize::Small: return 1.0;
    case FontSize::Medium: return kMediumScale;
    case FontSize::Large: return kLargeScale;
    }
    return 1.0;
}

int px(int basePixels)
{
    return qRound(basePixels * fontScale());
}

ThemeNotifier* ThemeNotifier::instance()
{
    static ThemeNotifier notifier;
    return &notifier;
}

}
