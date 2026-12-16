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

QString captureScript(int bytes)
{
    return QStringLiteral("stty raw -echo; printf READY; head -c %1 | tr '\\033' '^'; printf END").arg(bytes);
}

void sendWheel(TerminalWidget& widget, QPointF pos, int delta, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QWheelEvent wheel(pos, pos, QPoint(0, 0), QPoint(0, delta), Qt::NoButton, mods, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&widget, &wheel);
}

class RecordingTerminal : public TerminalWidget {
public:
    QList<QRect> paints;

protected:
    void paintEvent(QPaintEvent* event) override
    {
        paints.append(event->rect());
        TerminalWidget::paintEvent(event);
    }
};

}

class TstTerminalWidget : public QObject {
    Q_OBJECT

private slots:
    void defaultGridSize();
    void plainTextLandsOnScreen();
    void colorSequenceKeepsText();
    void twoColorsOnSameLineKeepText();
    void oscTitleIsEmitted();
    void startRunsProgramIntoScreen();
    void scrollbackKeepsHistory();
    void wheelScrollsHistory();
    void wheelGoesToMouseProgram();
    void wheelBecomesArrowsOnAltScreen();
    void wheelWithoutModesScrollsLocally();
    void shiftWheelScrollsLocallyWithMouse();
    void shiftHorizontalWheelScrollsLocally();
    void shiftPageUpScrollsOneScreen();
    void doubleClickSelectsWord();
    void hiddenCursorKeepsScreen();
    void partialUpdateRepaintsOnlyChangedCells();
    void biggerFontShrinksGrid();
    void ctrlCSendsEtxToProgram();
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

void TstTerminalWidget::twoColorsOnSameLineKeepText()
{
    TerminalWidget widget;
    widget.feed("\x1b[31mred\x1b[0m and \x1b[32mgreen\x1b[0m");
    QCOMPARE(widget.screenText(), QStringLiteral("red and green"));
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

void TstTerminalWidget::wheelGoesToMouseProgram()
{
    TerminalWidget widget;
    widget.feed("\x1b[?1000h\x1b[?1006h");
    QVERIFY(widget.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), captureScript(30)}));
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("READY")));
    sendWheel(widget, QPointF(0, 0), 120);
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("^[<64;1;1M^[<64;1;1M^[<64;1;1MEND")));
    QCOMPARE(widget.scrollOffset(), 0);
}

void TstTerminalWidget::wheelBecomesArrowsOnAltScreen()
{
    TerminalWidget widget;
    widget.feed("\x1b[?1049h");
    QVERIFY(widget.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), captureScript(9)}));
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("READY")));
    sendWheel(widget, QPointF(0, 0), 120);
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("^[A^[A^[AEND")));
}

void TstTerminalWidget::wheelWithoutModesScrollsLocally()
{
    TerminalWidget widget;
    feedNumberedLines(widget, 40);
    QVERIFY(widget.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), captureScript(1)}));
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("READY")));
    sendWheel(widget, QPointF(0, 0), 120);
    QCOMPARE(widget.scrollOffset(), 3);
    QTest::keyClick(&widget, Qt::Key_X);
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("xEND")));
}

void TstTerminalWidget::shiftWheelScrollsLocallyWithMouse()
{
    TerminalWidget widget;
    widget.feed("\x1b[?1000h\x1b[?1006h");
    feedNumberedLines(widget, 40);
    sendWheel(widget, QPointF(0, 0), 120, Qt::ShiftModifier);
    QCOMPARE(widget.scrollOffset(), 3);
}

void TstTerminalWidget::shiftHorizontalWheelScrollsLocally()
{
    TerminalWidget widget;
    widget.feed("\x1b[?1000h\x1b[?1006h");
    feedNumberedLines(widget, 40);
    QWheelEvent wheel(QPointF(0, 0), QPointF(0, 0), QPoint(0, 0), QPoint(120, 0), Qt::NoButton,
                      Qt::ShiftModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&widget, &wheel);
    QCOMPARE(widget.scrollOffset(), 3);
}

void TstTerminalWidget::shiftPageUpScrollsOneScreen()
{
    TerminalWidget widget;
    feedNumberedLines(widget, 60);
    QTest::keyClick(&widget, Qt::Key_PageUp, Qt::ShiftModifier);
    QCOMPARE(widget.scrollOffset(), widget.gridSize().height());
    QTest::keyClick(&widget, Qt::Key_PageDown, Qt::ShiftModifier);
    QCOMPARE(widget.scrollOffset(), 0);
    QTest::keyClick(&widget, Qt::Key_PageUp, Qt::ShiftModifier);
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

void TstTerminalWidget::partialUpdateRepaintsOnlyChangedCells()
{
    RecordingTerminal widget;
    widget.resize(800, 480);
    widget.show();
    widget.feed("abc\r\n");
    QTRY_VERIFY(!widget.paints.isEmpty());
    widget.paints.clear();

    widget.feed("x");
    QTRY_VERIFY(!widget.paints.isEmpty());
    QRect area;
    for (const QRect& rect : widget.paints) {
        area |= rect;
    }
    QVERIFY(area.width() < widget.width() / 4);
    QVERIFY(area.height() < widget.height() / 4);
    QVERIFY(area.top() > 0);
    QCOMPARE(area.left(), 0);
}

void TstTerminalWidget::biggerFontShrinksGrid()
{
    TerminalWidget widget;
    widget.resize(600, 300);
    widget.show();
    widget.feed("abc");
    const int before = widget.gridSize().width();

    widget.setFont(QFont(QStringLiteral("monospace"), 20));

    QVERIFY(widget.gridSize().width() < before);
    QCOMPARE(widget.screenText(), QStringLiteral("abc"));
}

void TstTerminalWidget::ctrlCSendsEtxToProgram()
{
#ifdef Q_OS_MACOS
    QSKIP("Ctrl do terminal e Qt::MetaModifier no macOS; o teste usa Qt::ControlModifier");
#endif
    TerminalWidget widget;
    QVERIFY(widget.start(QStringLiteral("/bin/sh"),
                         QStringList {QStringLiteral("-c"),
                                      QStringLiteral("stty raw -echo; printf READY; dd bs=1 count=1 2>/dev/null | od -An -tx1")}));
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral("READY")));
    QTest::keyClick(&widget, Qt::Key_C, Qt::ControlModifier);
    QTRY_VERIFY(widget.screenText().contains(QStringLiteral(" 03")));
}

QTEST_MAIN(TstTerminalWidget)
#include "tst_terminalwidget.moc"
