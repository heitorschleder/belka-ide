#include "diff/sidebysidediffview.h"

#include <QFont>
#include <QTextEdit>
#include <QSignalSpy>
#include <QTest>

using belka::diff::Chunk;
using belka::diff::ChunkKind;
using belka::diff::DiffDocument;
using belka::diff::SideBySideDiffView;

class tst_SideBySideDiffView : public QObject {
    Q_OBJECT

private slots:
    void emptyBeforeDocument();
    void loadsDocumentAndSelectsFirstChunk();
    void navigationStaysWithinBounds();
    void documentWithoutChunks();
    void survivesShowAndGoToChunk();
    void addedFileShowsOnlyRightSide();
    void removedFileShowsOnlyLeftSide();
    void bothSidesReturnForNextDocument();
    void fontChangeWidensNumberGutter();

private:
    static DiffDocument sampleDocument();
    static DiffDocument addedDocument();
    static DiffDocument removedDocument();
};

DiffDocument tst_SideBySideDiffView::addedDocument()
{
    DiffDocument doc;
    doc.rightTitle = QStringLiteral("novo");
    doc.rightLines = {QStringLiteral("um"), QStringLiteral("dois")};
    doc.chunks = {Chunk{0, 0, 0, 2, ChunkKind::Added}};
    return doc;
}

DiffDocument tst_SideBySideDiffView::removedDocument()
{
    DiffDocument doc;
    doc.leftTitle = QStringLiteral("antigo");
    doc.leftLines = {QStringLiteral("um"), QStringLiteral("dois")};
    doc.chunks = {Chunk{0, 2, 0, 0, ChunkKind::Removed}};
    return doc;
}

DiffDocument tst_SideBySideDiffView::sampleDocument()
{
    DiffDocument doc;
    doc.leftTitle = QStringLiteral("antes");
    doc.rightTitle = QStringLiteral("depois");
    for (int i = 0; i < 10; ++i) {
        doc.leftLines.append(QStringLiteral("linha %1").arg(i));
        doc.rightLines.append(QStringLiteral("linha %1").arg(i));
    }
    doc.rightLines[1] = QStringLiteral("linha 1 alterada");
    doc.rightLines[4] = QStringLiteral("linha 4 alterada");
    doc.rightLines[7] = QStringLiteral("linha 7 alterada");

    doc.chunks = {
        Chunk{1, 1, 1, 1, ChunkKind::Modified},
        Chunk{4, 1, 4, 1, ChunkKind::Modified},
        Chunk{7, 1, 7, 1, ChunkKind::Modified},
    };
    return doc;
}

void tst_SideBySideDiffView::emptyBeforeDocument()
{
    SideBySideDiffView view;
    QCOMPARE(view.chunkCount(), 0);
    QCOMPARE(view.currentChunk(), -1);
}

void tst_SideBySideDiffView::loadsDocumentAndSelectsFirstChunk()
{
    SideBySideDiffView view;
    QSignalSpy spy(&view, &SideBySideDiffView::currentChunkChanged);

    const DiffDocument doc = sampleDocument();
    view.setDocument(doc);

    QCOMPARE(view.chunkCount(), 3);
    QCOMPARE(view.currentChunk(), 0);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst(), (QVariantList{0, 3}));
    QCOMPARE(view.document().leftLines, doc.leftLines);
}

void tst_SideBySideDiffView::navigationStaysWithinBounds()
{
    SideBySideDiffView view;
    view.setDocument(sampleDocument());

    view.nextChunk();
    view.nextChunk();
    QCOMPARE(view.currentChunk(), 2);

    view.nextChunk();
    QCOMPARE(view.currentChunk(), 2);

    view.previousChunk();
    QCOMPARE(view.currentChunk(), 1);

    view.goToChunk(10);
    QCOMPARE(view.currentChunk(), 1);

    view.goToChunk(-1);
    QCOMPARE(view.currentChunk(), 1);
}

void tst_SideBySideDiffView::documentWithoutChunks()
{
    SideBySideDiffView view;
    QSignalSpy spy(&view, &SideBySideDiffView::currentChunkChanged);

    DiffDocument doc;
    doc.leftLines = {QStringLiteral("a")};
    doc.rightLines = {QStringLiteral("a")};
    view.setDocument(doc);

    QCOMPARE(view.chunkCount(), 0);
    QCOMPARE(view.currentChunk(), -1);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst(), (QVariantList{-1, 0}));
}

void tst_SideBySideDiffView::survivesShowAndGoToChunk()
{
    SideBySideDiffView view;
    view.resize(400, 300);
    view.setDocument(sampleDocument());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    view.goToChunk(2);
    QCOMPARE(view.currentChunk(), 2);
}

void tst_SideBySideDiffView::addedFileShowsOnlyRightSide()
{
    SideBySideDiffView view;
    view.setDocument(addedDocument());

    QVERIFY(view.findChild<QTextEdit*>(QStringLiteral("leftEditor"))->isHidden());
    QVERIFY(view.findChild<QWidget*>(QStringLiteral("leftGutter"))->isHidden());
    QVERIFY(view.findChild<QWidget*>(QStringLiteral("connectorStrip"))->isHidden());
    QVERIFY(!view.findChild<QTextEdit*>(QStringLiteral("rightEditor"))->isHidden());
    QVERIFY(!view.findChild<QWidget*>(QStringLiteral("rightGutter"))->isHidden());
}

void tst_SideBySideDiffView::removedFileShowsOnlyLeftSide()
{
    SideBySideDiffView view;
    view.setDocument(removedDocument());

    QVERIFY(!view.findChild<QTextEdit*>(QStringLiteral("leftEditor"))->isHidden());
    QVERIFY(!view.findChild<QWidget*>(QStringLiteral("leftGutter"))->isHidden());
    QVERIFY(view.findChild<QWidget*>(QStringLiteral("connectorStrip"))->isHidden());
    QVERIFY(view.findChild<QTextEdit*>(QStringLiteral("rightEditor"))->isHidden());
    QVERIFY(view.findChild<QWidget*>(QStringLiteral("rightGutter"))->isHidden());
}

void tst_SideBySideDiffView::bothSidesReturnForNextDocument()
{
    SideBySideDiffView view;
    view.setDocument(addedDocument());
    view.setDocument(sampleDocument());

    QVERIFY(!view.findChild<QTextEdit*>(QStringLiteral("leftEditor"))->isHidden());
    QVERIFY(!view.findChild<QTextEdit*>(QStringLiteral("rightEditor"))->isHidden());
    QVERIFY(!view.findChild<QWidget*>(QStringLiteral("connectorStrip"))->isHidden());
}

void tst_SideBySideDiffView::fontChangeWidensNumberGutter()
{
    SideBySideDiffView view;
    view.setDocument(sampleDocument());
    QWidget* gutter = view.findChild<QWidget*>(QStringLiteral("leftGutter"));
    QTextEdit* editor = view.findChild<QTextEdit*>(QStringLiteral("leftEditor"));
    const int before = gutter->width();

    QFont bigger = view.font();
    bigger.setPointSize(24);
    view.setFont(bigger);

    QVERIFY(gutter->width() > before);
    QCOMPARE(editor->font().pointSize(), 24);
}

QTEST_MAIN(tst_SideBySideDiffView)
#include "tst_sidebysidediffview.moc"
