#include "git/documentbuilder.h"

#include <QTest>

using belka::diff::Chunk;
using belka::diff::ChunkKind;
using belka::git::DiffLine;
using belka::git::FileDiff;
using belka::git::Hunk;
using belka::git::LineKind;
using belka::git::toDocument;

namespace {

DiffLine line(LineKind kind, const char* text)
{
    DiffLine result;
    result.kind = kind;
    result.text = QString::fromUtf8(text);
    return result;
}

void compareChunk(const Chunk& actual, const Chunk& expected)
{
    QCOMPARE(actual.leftStart, expected.leftStart);
    QCOMPARE(actual.leftCount, expected.leftCount);
    QCOMPARE(actual.rightStart, expected.rightStart);
    QCOMPARE(actual.rightCount, expected.rightCount);
    QCOMPARE(actual.kind, expected.kind);
}

}

class TstDocumentBuilder : public QObject {
    Q_OBJECT

private slots:
    void modifiedAndAddedChunks();
    void newFile();
    void deletedFile();
    void titles();
};

void TstDocumentBuilder::modifiedAndAddedChunks()
{
    FileDiff fileDiff;
    fileDiff.change.path = QStringLiteral("a.txt");
    fileDiff.oldText = QStringLiteral("a\nb\nc\n");
    fileDiff.newText = QStringLiteral("a\nB\nc\nd\n");

    Hunk hunk;
    hunk.oldStart = 1;
    hunk.oldCount = 3;
    hunk.newStart = 1;
    hunk.newCount = 4;
    hunk.lines = {
        line(LineKind::Context, "a"),
        line(LineKind::Removed, "b"),
        line(LineKind::Added, "B"),
        line(LineKind::Context, "c"),
        line(LineKind::Added, "d"),
    };
    fileDiff.hunks = {hunk};

    const auto document = toDocument(fileDiff);
    QCOMPARE(document.leftLines, QStringList({"a", "b", "c"}));
    QCOMPARE(document.rightLines, QStringList({"a", "B", "c", "d"}));
    QCOMPARE(document.chunks.size(), qsizetype(2));
    compareChunk(document.chunks[0], Chunk{1, 1, 1, 1, ChunkKind::Modified});
    compareChunk(document.chunks[1], Chunk{3, 0, 3, 1, ChunkKind::Added});
}

void TstDocumentBuilder::newFile()
{
    FileDiff fileDiff;
    fileDiff.change.path = QStringLiteral("x.txt");
    fileDiff.change.kind = belka::git::ChangeKind::Added;
    fileDiff.newText = QStringLiteral("x\ny\n");

    Hunk hunk;
    hunk.oldStart = 0;
    hunk.oldCount = 0;
    hunk.newStart = 1;
    hunk.newCount = 2;
    hunk.lines = {line(LineKind::Added, "x"), line(LineKind::Added, "y")};
    fileDiff.hunks = {hunk};

    const auto document = toDocument(fileDiff);
    QVERIFY(document.leftLines.isEmpty());
    QCOMPARE(document.rightLines, QStringList({"x", "y"}));
    QCOMPARE(document.chunks.size(), qsizetype(1));
    compareChunk(document.chunks[0], Chunk{0, 0, 0, 2, ChunkKind::Added});
}

void TstDocumentBuilder::deletedFile()
{
    FileDiff fileDiff;
    fileDiff.change.path = QStringLiteral("gone.txt");
    fileDiff.change.kind = belka::git::ChangeKind::Deleted;
    fileDiff.oldText = QStringLiteral("x\n");

    Hunk hunk;
    hunk.oldStart = 1;
    hunk.oldCount = 1;
    hunk.newStart = 0;
    hunk.newCount = 0;
    hunk.lines = {line(LineKind::Removed, "x")};
    fileDiff.hunks = {hunk};

    const auto document = toDocument(fileDiff);
    QCOMPARE(document.leftLines, QStringList({"x"}));
    QVERIFY(document.rightLines.isEmpty());
    QCOMPARE(document.chunks.size(), qsizetype(1));
    compareChunk(document.chunks[0], Chunk{0, 1, 0, 0, ChunkKind::Removed});
}

void TstDocumentBuilder::titles()
{
    FileDiff fileDiff;
    fileDiff.change.oldPath = QStringLiteral("old.txt");
    fileDiff.change.path = QStringLiteral("new.txt");

    const auto document = toDocument(fileDiff);
    QCOMPARE(document.leftTitle, QStringLiteral("old.txt"));
    QCOMPARE(document.rightTitle, QStringLiteral("new.txt"));
}

QTEST_GUILESS_MAIN(TstDocumentBuilder)
#include "tst_documentbuilder.moc"
