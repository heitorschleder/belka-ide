#include "theme/theme.h"

#include <QFontDatabase>
#include <QTest>

namespace theme = belka::theme;

class TstBundledFonts : public QObject {
    Q_OBJECT

private slots:
    void registeredFamiliesAreAvailable();
    void monoFontUsesJetBrainsMono();
    void uiFontUsesInter();
};

void TstBundledFonts::registeredFamiliesAreAvailable()
{
    theme::loadBundledFonts();
    const QStringList families = QFontDatabase::families();
    QVERIFY(families.contains(QStringLiteral("JetBrains Mono")));
    QVERIFY(families.contains(QStringLiteral("Inter")));
}

void TstBundledFonts::monoFontUsesJetBrainsMono()
{
    theme::loadBundledFonts();
    QCOMPARE(theme::monoFont().family(), QStringLiteral("JetBrains Mono"));
}

void TstBundledFonts::uiFontUsesInter()
{
    theme::loadBundledFonts();
    QCOMPARE(theme::uiFont().family(), QStringLiteral("Inter"));
}

QTEST_MAIN(TstBundledFonts)
#include "tst_bundledfonts.moc"
