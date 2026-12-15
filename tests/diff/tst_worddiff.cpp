#include "diff/worddiff.h"

#include <QTest>

using belka::diff::ChunkWordDiff;
using belka::diff::LineRange;
using belka::diff::Range;
using belka::diff::chunkWordDiff;
using belka::diff::wordDiff;

class TstWordDiff : public QObject {
    Q_OBJECT

private slots:
    void changedToken();
    void equalLines();
    void insertedTokens();
    void emptyOldLine();
    void whitespaceToken();
    void chunkReformatted();
    void chunkTokenChanged();
    void chunkInsertedLine();
    void chunkIndentationOnly();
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

void TstWordDiff::chunkReformatted()
{
    const auto result = chunkWordDiff(
        {QStringLiteral("f(@A Long x, @B Long y) {")},
        {QStringLiteral("f("), QStringLiteral("    @A Long x,"), QStringLiteral("    @B Long y) {")});
    QVERIFY(result.oldRanges.isEmpty());
    QVERIFY(result.newRanges.isEmpty());
}

void TstWordDiff::chunkTokenChanged()
{
    const auto result = chunkWordDiff({QStringLiteral("branches: [dev, master]")},
                                      {QStringLiteral("branches: [dev, main]")});
    QCOMPARE(result.oldRanges, QList<LineRange>({{0, 16, 6}}));
    QCOMPARE(result.newRanges, QList<LineRange>({{0, 16, 4}}));
}

void TstWordDiff::chunkInsertedLine()
{
    const auto result = chunkWordDiff({QStringLiteral("a(x)"), QStringLiteral("b(y)")},
                                      {QStringLiteral("a(x)"), QStringLiteral("z(w)"), QStringLiteral("b(y)")});
    QVERIFY(result.oldRanges.isEmpty());
    QVERIFY(!result.newRanges.isEmpty());
    for (const LineRange& range : result.newRanges)
        QCOMPARE(range.line, 1);
}

void TstWordDiff::chunkIndentationOnly()
{
    const auto result = chunkWordDiff({QStringLiteral("  x = 1;")}, {QStringLiteral("    x = 1;")});
    QVERIFY(result.oldRanges.isEmpty());
    QVERIFY(result.newRanges.isEmpty());
}

QTEST_GUILESS_MAIN(TstWordDiff)
#include "tst_worddiff.moc"
