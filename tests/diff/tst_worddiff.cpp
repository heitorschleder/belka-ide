#include "diff/worddiff.h"

#include <QTest>

using belka::diff::Range;
using belka::diff::wordDiff;

class TstWordDiff : public QObject {
    Q_OBJECT

private slots:
    void changedToken();
    void equalLines();
    void insertedTokens();
    void emptyOldLine();
    void whitespaceToken();
};

void TstWordDiff::changedToken()
{
    const auto result = wordDiff(QStringLiteral("int a = 1;"), QStringLiteral("int a = 2;"));
    QCOMPARE(result.oldRanges, QList<Range>({{8, 1}}));
    QCOMPARE(result.newRanges, QList<Range>({{8, 1}}));
}

void TstWordDiff::equalLines()
{
    const auto result = wordDiff(QStringLiteral("same line"), QStringLiteral("same line"));
    QVERIFY(result.oldRanges.isEmpty());
    QVERIFY(result.newRanges.isEmpty());
}

void TstWordDiff::insertedTokens()
{
    const auto result = wordDiff(QStringLiteral("foo(bar)"), QStringLiteral("foo(baz, qux)"));
    QCOMPARE(result.oldRanges, QList<Range>({{4, 3}}));
    QCOMPARE(result.newRanges, QList<Range>({{4, 8}}));
}

void TstWordDiff::emptyOldLine()
{
    const auto result = wordDiff(QString(), QStringLiteral("abc"));
    QVERIFY(result.oldRanges.isEmpty());
    QCOMPARE(result.newRanges, QList<Range>({{0, 3}}));
}

void TstWordDiff::whitespaceToken()
{
    const auto result = wordDiff(QStringLiteral("return x;"), QStringLiteral("return  x;"));
    QCOMPARE(result.oldRanges, QList<Range>({{6, 1}}));
    QCOMPARE(result.newRanges, QList<Range>({{6, 2}}));
}

QTEST_GUILESS_MAIN(TstWordDiff)
#include "tst_worddiff.moc"
