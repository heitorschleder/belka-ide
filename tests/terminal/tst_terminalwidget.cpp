#include "terminal/terminalwidget.h"

#include <QSignalSpy>
#include <QTest>

using belka::terminal::TerminalWidget;

class TstTerminalWidget : public QObject {
    Q_OBJECT

private slots:
    void defaultGridSize();
    void plainTextLandsOnScreen();
    void colorSequenceKeepsText();
    void oscTitleIsEmitted();
    void startRunsProgramIntoScreen();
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

QTEST_MAIN(TstTerminalWidget)
#include "tst_terminalwidget.moc"
