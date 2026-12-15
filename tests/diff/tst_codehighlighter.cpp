#include "diff/codehighlighter.h"

#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

using belka::diff::CodeHighlighter;
using belka::diff::Language;
using belka::diff::languageForFile;

class TstCodeHighlighter : public QObject {
    Q_OBJECT

private slots:
    void languageFromFileName();
    void keywordsAndComments();
    void blockCommentSpansLines();

private:
    static QColor formatColorAt(const QTextBlock& block, int column);
};

QColor TstCodeHighlighter::formatColorAt(const QTextBlock& block, int column)
{
    for (const QTextLayout::FormatRange& range : block.layout()->formats()) {
        if (column >= range.start && column < range.start + range.length) {
            return range.format.foreground().color();
        }
    }
    return QColor();
}

void TstCodeHighlighter::languageFromFileName()
{
    QCOMPARE(languageForFile("a/B.java"), Language::Java);
    QCOMPARE(languageForFile("x.yaml"), Language::Yaml);
    QCOMPARE(languageForFile("CMakeLists.txt"), Language::CMake);
    QCOMPARE(languageForFile("foo"), Language::None);
}

void TstCodeHighlighter::keywordsAndComments()
{
    QTextDocument document;
    document.setPlainText("public class A { // oi");
    CodeHighlighter highlighter(&document, Language::Java);
    highlighter.rehighlight();

    const QTextBlock block = document.firstBlock();
    QCOMPARE(formatColorAt(block, 0), QColor("#CF8E6D"));
    QCOMPARE(formatColorAt(block, 17), QColor("#7A7E85"));
}

void TstCodeHighlighter::blockCommentSpansLines()
{
    QTextDocument document;
    document.setPlainText("/* a\nb */ int x;");
    CodeHighlighter highlighter(&document, Language::Java);
    highlighter.rehighlight();

    const QTextBlock second = document.firstBlock().next();
    QCOMPARE(formatColorAt(second, 0), QColor("#7A7E85"));
    QCOMPARE(formatColorAt(second, 5), QColor("#CF8E6D"));
}

QTEST_GUILESS_MAIN(TstCodeHighlighter)
#include "tst_codehighlighter.moc"
