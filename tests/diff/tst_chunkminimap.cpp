#include "diff/chunkminimap.h"

#include <memory>

#include <QImage>
#include <QRect>
#include <QSignalSpy>
#include <QTest>

using belka::diff::ChunkKind;
using belka::diff::ChunkMinimap;
using belka::diff::MinimapMark;

class tst_ChunkMinimap : public QObject {
    Q_OBJECT

private slots:
    void marksAreProportionalToDocumentPosition();
    void singleLineMarkHasMinimumHeight();
    void clickRequestsProportionalLine();
    void visibleAreaFollowsScroll();
    void visibleAreaHasMinimumHeight();
    void currentMarkIsOutlined();
    void emptyDocumentHasNoMarks();

private:
    static ChunkMinimap* shownMinimap(int height);
};

ChunkMinimap* tst_ChunkMinimap::shownMinimap(int height)
{
    auto* minimap = new ChunkMinimap;
    minimap->resize(10, height);
    minimap->show();
    static_cast<void>(QTest::qWaitForWindowExposed(minimap));
    return minimap;
}

void tst_ChunkMinimap::marksAreProportionalToDocumentPosition()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(200);
    minimap->setMarks({{50, 20, ChunkKind::Modified, false}, {150, 10, ChunkKind::Added, false}});

    QCOMPARE(minimap->markRects().size(), qsizetype(2));
    QCOMPARE(minimap->markRects().at(0), QRect(1, 50, 8, 20));
    QCOMPARE(minimap->markRects().at(1), QRect(1, 150, 8, 10));
}

void tst_ChunkMinimap::singleLineMarkHasMinimumHeight()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(1000);
    minimap->setMarks({{500, 1, ChunkKind::Removed, false}});

    QCOMPARE(minimap->markRects().size(), qsizetype(1));
    QCOMPARE(minimap->markRects().at(0).top(), 100);
    QCOMPARE(minimap->markRects().at(0).height(), 3);
}

void tst_ChunkMinimap::clickRequestsProportionalLine()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(1000);
    QSignalSpy spy(minimap.get(), &ChunkMinimap::lineRequested);

    QTest::mouseClick(minimap.get(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 100));

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toDouble(), 500.0);
}

void tst_ChunkMinimap::visibleAreaFollowsScroll()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(200);

    minimap->setVisibleLines(100, 149);
    QCOMPARE(minimap->visibleRect(), QRect(0, 100, 10, 50));

    minimap->setVisibleLines(0, 9);
    QCOMPARE(minimap->visibleRect(), QRect(0, 0, 10, 10));
}

void tst_ChunkMinimap::visibleAreaHasMinimumHeight()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(2000);
    minimap->setVisibleLines(10, 10);

    QCOMPARE(minimap->visibleRect().height(), 6);
}

void tst_ChunkMinimap::currentMarkIsOutlined()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(200);
    minimap->setMarks({{10, 5, ChunkKind::Modified, true}, {100, 5, ChunkKind::Modified, false}});
    minimap->setVisibleLines(150, 151);

    const QImage image = minimap->grab().toImage();

    QCOMPARE(image.pixelColor(1, 10), QColor(Qt::white));
    QVERIFY(image.pixelColor(1, 100) != QColor(Qt::white));
}

void tst_ChunkMinimap::emptyDocumentHasNoMarks()
{
    std::unique_ptr<ChunkMinimap> minimap(shownMinimap(200));
    minimap->setTotalLines(0);
    minimap->setMarks({{0, 3, ChunkKind::Added, true}});

    QVERIFY(minimap->markRects().isEmpty());
    QVERIFY(minimap->visibleRect().isEmpty());
}

QTEST_MAIN(tst_ChunkMinimap)
#include "tst_chunkminimap.moc"
