#include "theme/theme.h"
#include "app/toolrail.h"

#include <QImage>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

using belka::app::ToolRail;
namespace theme = belka::theme;

class TstAccent : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void defaultIsYellowWithDarkText();
    void setAccentStoresChoiceAndEmitsOnce();
    void statusWorkingDoesNotFollowAccent();
    void checkedToolButtonPaintsAccentWithoutRestart();

private:
    QColor checkedButtonPixel(ToolRail& rail) const;

    QTemporaryDir m_dir;
};

void TstAccent::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TstAccent::cleanupTestCase()
{
    theme::setAccent(theme::Accent::Yellow);
}

void TstAccent::defaultIsYellowWithDarkText()
{
    QCOMPARE(theme::accentChoice(), theme::Accent::Yellow);
    QCOMPARE(theme::accent().name(), QStringLiteral("#f2c14e"));
    QCOMPARE(theme::accentHover().name(), QStringLiteral("#f5ce6e"));
    QCOMPARE(theme::accentText().name(), QStringLiteral("#1e1f22"));
    QCOMPARE(theme::accentSoft().alpha(), 46);
}

void TstAccent::setAccentStoresChoiceAndEmitsOnce()
{
    QSignalSpy spy(theme::ThemeNotifier::instance(), &theme::ThemeNotifier::accentChanged);

    theme::setAccent(theme::Accent::Red);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(theme::accentChoice(), theme::Accent::Red);
    QCOMPARE(theme::accent().name(), QStringLiteral("#d9534f"));
    QCOMPARE(theme::accentHover().name(), QStringLiteral("#df6b67"));
    QCOMPARE(theme::accentText().name(), QStringLiteral("#ffffff"));

    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(settings.value(QStringLiteral("appearance/accent")).toInt(), 3);

    theme::setAccent(theme::Accent::Red);
    QCOMPARE(spy.count(), 1);
}

void TstAccent::statusWorkingDoesNotFollowAccent()
{
    theme::setAccent(theme::Accent::Orange);
    QCOMPARE(theme::statusWorking.name(), QStringLiteral("#3574f0"));
    theme::setAccent(theme::Accent::Yellow);
}

void TstAccent::checkedToolButtonPaintsAccentWithoutRestart()
{
    theme::setAccent(theme::Accent::Yellow);
    ToolRail rail;
    rail.setCurrent(ToolRail::Tool::Console);
    rail.resize(120, 600);
    rail.show();
    QVERIFY(QTest::qWaitForWindowExposed(&rail));
    QCOMPARE(checkedButtonPixel(rail), theme::accent());

    theme::setAccent(theme::Accent::Blue);
    rail.update();
    QTRY_COMPARE(checkedButtonPixel(rail), theme::accent());
    QCOMPARE(theme::accent().name(), QStringLiteral("#3574f0"));

    theme::setAccent(theme::Accent::Yellow);
}

QColor TstAccent::checkedButtonPixel(ToolRail& rail) const
{
    for (QToolButton* button : rail.findChildren<QToolButton*>()) {
        if (!button->isChecked())
            continue;
        const QPoint point = button->geometry().topLeft() + QPoint(3, button->height() / 2);
        return rail.grab().toImage().pixelColor(point);
    }
    return QColor();
}

QTEST_MAIN(TstAccent)
#include "tst_accent.moc"
