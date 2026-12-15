#include "diff/unifieddiffview.h"

#include <QFont>
#include <QSignalSpy>
#include <QTextEdit>
#include <QTest>

using belka::diff::Chunk;
using belka::diff::ChunkKind;
using belka::diff::DiffDocument;
using belka::diff::UnifiedDiffView;

class tst_UnifiedDiffView : public QObject {
    Q_OBJECT

private slots:
    void buildsRowsForModifiedAndAdded();
    void buildsRowsForRemoved();
    void navigationStaysWithinBounds();
    void documentWithoutChunks();
    void survivesShowAndGoToChunk();
    void fontChangeWidensNumberGutter();

private:
    static DiffDocument modifiedAndAdded();
    static DiffDocument twoChunks();
};

DiffDocument tst_UnifiedDiffView::modifiedAndAdded()
{
    DiffDocument doc;
    doc.leftLines = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
    doc.rightLines = {QStringLiteral("a"), QStringLiteral("B"), QStringLiteral("c"), QStringLiteral("d"),
                      QStringLiteral("e")};
    doc.chunks = {
        Chunk{1, 1, 1, 1, ChunkKind::Modified},
        Chunk{4, 0, 4, 1, ChunkKind::Added},
    };
    return doc;
}

DiffDocument tst_UnifiedDiffView::twoChunks()
{
    DiffDocument doc;
    doc.leftLines = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
    doc.rightLines = {QStringLiteral("a"), QStringLiteral("B"), QStringLiteral("c"), QStringLiteral("D")};
    doc.chunks = {
        Chunk{1, 1, 1, 1, ChunkKind::Modified},
        Chunk{3, 1, 3, 1, ChunkKind::Modified},
    };
    return doc;
}

void tst_UnifiedDiffView::buildsRowsForModifiedAndAdded()
{
    UnifiedDiffView view;
    view.setDocument(modifiedAndAdded());
    QCOMPARE(view.rowCount(), 6);
    QCOMPARE(view.chunkCount(), 2);
}

void tst_UnifiedDiffView::buildsRowsForRemoved()
{
    DiffDocument doc;
    doc.leftLines = {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("z")};
    doc.rightLines = {QStringLiteral("x"), QStringLiteral("z")};
    doc.chunks = {Chunk{1, 1, 1, 0, ChunkKind::Removed}};

    UnifiedDiffView view;
    view.setDocument(doc);
    QCOMPARE(view.rowCount(), 3);
}

void tst_UnifiedDiffView::navigationStaysWithinBounds()
{
    UnifiedDiffView view;
    QSignalSpy spy(&view, &UnifiedDiffView::currentChunkChanged);
    view.setDocument(twoChunks());

    QCOMPARE(view.currentChunk(), 0);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst(), (QVariantList{0, 2}));

    view.nextChunk();
    QCOMPARE(view.currentChunk(), 1);

    view.nextChunk();
    QCOMPARE(view.currentChunk(), 1);

    view.previousChunk();
    QCOMPARE(view.currentChunk(), 0);

    view.goToChunk(5);
    QCOMPARE(view.currentChunk(), 0);
}

void tst_UnifiedDiffView::documentWithoutChunks()
{
    UnifiedDiffView view;
    QSignalSpy spy(&view, &UnifiedDiffView::currentChunkChanged);

    DiffDocument doc;
    doc.leftLines = {QStringLiteral("a"), QStringLiteral("b")};
    doc.rightLines = {QStringLiteral("a"), QStringLiteral("b")};
    view.setDocument(doc);

    QCOMPARE(view.currentChunk(), -1);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst(), (QVariantList{-1, 0}));
    QCOMPARE(view.rowCount(), static_cast<int>(doc.rightLines.size()));
}

void tst_UnifiedDiffView::survivesShowAndGoToChunk()
{
    UnifiedDiffView view;
    view.resize(400, 300);
    view.setDocument(twoChunks());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    view.goToChunk(1);
    QCOMPARE(view.currentChunk(), 1);
}

void tst_UnifiedDiffView::fontChangeWidensNumberGutter()
{
    UnifiedDiffView view;
    view.setDocument(twoChunks());
    QWidget* gutter = view.findChild<QWidget*>(QStringLiteral("lineGutter"));
    QTextEdit* editor = view.findChild<QTextEdit*>(QStringLiteral("diffEditor"));
    const int before = gutter->width();

    QFont bigger = view.font();
    bigger.setPointSize(24);
    view.setFont(bigger);

    QVERIFY(gutter->width() > before);
    QCOMPARE(editor->font().pointSize(), 24);
}

QTEST_MAIN(tst_UnifiedDiffView)
#include "tst_unifieddiffview.moc"
