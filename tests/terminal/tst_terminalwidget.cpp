#include "terminal/terminalwidget.h"

#include <QApplication>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

using belka::terminal::TerminalWidget;

namespace {

void feedNumberedLines(TerminalWidget& widget, int count)
{
    for (int n = 1; n <= count; ++n) {
        widget.feed(QByteArray("linha ") + QByteArray::number(n) + "\r\n");
    }
}

}

class TstTerminalWidget : public QObject {
    Q_OBJECT

private slots:
    void defaultGridSize();
    void plainTextLandsOnScreen();
    void colorSequenceKeepsText();
    void oscTitleIsEmitted();
    void startRunsProgramIntoScreen();
    void scrollbackKeepsHistory();
    void wheelScrollsHistory();
    void doubleClickSelectsWord();
    void hiddenCursorKeepsScreen();
};

void TstTerminalWidget::defaultGridSize()
{
    TerminalWidget widget;
    QCOMPARE(widget.gridSize(), QSize(80, 24));
}

void TstTerminalWidget::plainTextLandsOnScreen()
{
    TerminalWidget widget;
    widget.feed("abc\r\ndef");
    QCOMPARE(widget.screenText(), QStringLiteral("abc\ndef"));
}

void TstTerminalWidget::colorSequenceKeepsText()
{
    TerminalWidget widget;
    widget.feed("\x1b[31mred\x1b[0m");
    QCOMPARE(widget.screenText(), QStringLiteral("red"));
}

void TstTerminalWidget::oscTitleIsEmitted()
{
    TerminalWidget widget;
    QSignalSpy titles(&widget, &TerminalWidget::titleChanged);
    widget.feed("\x1b]0;Hello\x07");
    QCOMPARE(titles.count(), 1);
    QCOMPARE(titles.at(0).at(0).toString(), QStringLiteral("Hello"));
}

void TstTerminalWidget::startRunsProgramIntoScreen()
{
    TerminalWidget widget;
    QSignalSpy finished(&widget, &TerminalWidget::finished);
    QVERIFY(widget.start(QStringLiteral("/bin/echo"), QStringList {QStringLiteral("hi")}));
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("hi")));
    QTRY_COMPARE(finished.count(), 1);
}

void TstTerminalWidget::scrollbackKeepsHistory()
{
    TerminalWidget widget;
    feedNumberedLines(widget, 40);
    QVERIFY(widget.scrollbackLines() >= 16);
}

void TstTerminalWidget::wheelScrollsHistory()
{
    TerminalWidget widget;
    feedNumberedLines(widget, 40);
    QWheelEvent wheel(QPointF(10, 10), QPointF(10, 10), QPoint(0, 0), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&widget, &wheel);
    QCOMPARE(widget.scrollOffset(), 3);
    widget.feed("x");
    QCOMPARE(widget.scrollOffset(), 3);
    QTest::keyClick(&widget, Qt::Key_A);
    QCOMPARE(widget.scrollOffset(), 0);
}

void TstTerminalWidget::doubleClickSelectsWord()
{
    TerminalWidget widget;
    widget.resize(800, 480);
    widget.show();
    widget.feed("hello world");
    const QSize grid = widget.gridSize();
    const int cellW = widget.width() / grid.width();
    const int cellH = widget.height() / grid.height();
    QTest::mouseDClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(cellW + 1, cellH / 2));
    QCOMPARE(widget.selectedText(), QStringLiteral("hello"));
}

void TstTerminalWidget::hiddenCursorKeepsScreen()
{
    TerminalWidget widget;
    widget.feed("abc");
    const QString before = widget.screenText();
    widget.feed("\x1b[?25l");
    QCOMPARE(widget.screenText(), before);
}

QTEST_MAIN(TstTerminalWidget)
#include "tst_terminalwidget.moc"
