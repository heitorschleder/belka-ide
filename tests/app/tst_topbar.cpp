#include "app/frameless.h"
#include "app/topbar.h"

#include <QCoreApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>
#include <QWidget>

using belka::app::FramelessResizer;
using belka::app::TopBar;

namespace {

QToolButton* buttonWithToolTip(TopBar& bar, const QString& toolTip)
{
    for (QToolButton* button : bar.findChildren<QToolButton*>()) {
        if (button->toolTip() == toolTip) {
            return button;
        }
    }
    return nullptr;
}

QToolButton* buttonWithText(TopBar& bar, const QString& fragment)
{
    for (QToolButton* button : bar.findChildren<QToolButton*>()) {
        if (button->text().contains(fragment)) {
            return button;
        }
    }
    return nullptr;
}

QLabel* labelWithText(TopBar& bar, const QString& text)
{
    for (QLabel* label : bar.findChildren<QLabel*>()) {
        if (label->text() == text) {
            return label;
        }
    }
    return nullptr;
}

void sendMouseMove(QWidget* target, const QPoint& localPos)
{
    const QPointF local(localPos);
    const QPointF global(target->mapToGlobal(localPos));
    QMouseEvent event(QEvent::MouseMove, local, global, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &event);
}

}

class TstTopBar : public QObject {
    Q_OBJECT

private slots:
    void countersShowNumbers();
    void closeButtonEmitsCloseRequested();
    void maximizeButtonEmitsMaximizeToggled();
    void branchIsHiddenWhenEmpty();
    void searchButtonOpensField();
    void enterEmitsSearchRequested();
    void escapeCollapsesSearchField();
    void resizerLeavesCursorAloneInCenter();
    void resizerShowsResizeCursorOnEdge();
    void resizerSurvivesDestruction();
    void grabForReview();
};

void TstTopBar::countersShowNumbers()
{
    TopBar bar;
    bar.setCounts(2, 1, 0);

    QVERIFY(buttonWithText(bar, QStringLiteral("trabalhando"))->text().contains(QLatin1Char('2')));
    QVERIFY(buttonWithText(bar, QStringLiteral("bloqueado"))->text().contains(QLatin1Char('1')));
    QVERIFY(buttonWithText(bar, QStringLiteral("concluídos"))->text().contains(QLatin1Char('0')));
    QCOMPARE(buttonWithText(bar, QStringLiteral("bloqueado"))->text(), QStringLiteral("1 bloqueado"));
}

void TstTopBar::closeButtonEmitsCloseRequested()
{
    TopBar bar;
    QSignalSpy spy(&bar, &TopBar::closeRequested);

    QToolButton* close = buttonWithToolTip(bar, QStringLiteral("Fechar"));
    QVERIFY(close != nullptr);
    close->click();

    QCOMPARE(spy.count(), 1);
}

void TstTopBar::maximizeButtonEmitsMaximizeToggled()
{
    TopBar bar;
    QSignalSpy spy(&bar, &TopBar::maximizeToggled);

    QToolButton* maximize = buttonWithToolTip(bar, QStringLiteral("Maximizar"));
    QVERIFY(maximize != nullptr);
    maximize->click();

    QCOMPARE(spy.count(), 1);
}

void TstTopBar::branchIsHiddenWhenEmpty()
{
    TopBar bar;
    bar.setBranch(QStringLiteral("main"));
    QLabel* branch = labelWithText(bar, QStringLiteral("main"));
    QVERIFY(branch != nullptr);
    QVERIFY(!branch->isHidden());

    bar.setBranch(QString());
    QVERIFY(branch->isHidden());
}

void TstTopBar::searchButtonOpensField()
{
    TopBar bar;
    QLineEdit* field = bar.findChild<QLineEdit*>();
    QVERIFY(field != nullptr);
    QVERIFY(field->isHidden());

    QToolButton* search = buttonWithToolTip(bar, QStringLiteral("Buscar"));
    QVERIFY(search != nullptr);
    search->click();

    QVERIFY(!field->isHidden());
    QVERIFY(search->isHidden());
}

void TstTopBar::enterEmitsSearchRequested()
{
    TopBar bar;
    QLineEdit* field = bar.findChild<QLineEdit*>();
    QVERIFY(field != nullptr);
    QSignalSpy spy(&bar, &TopBar::searchRequested);

    field->setText(QStringLiteral("agente"));
    emit field->returnPressed();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toString(), QStringLiteral("agente"));
}

void TstTopBar::escapeCollapsesSearchField()
{
    TopBar bar;
    QLineEdit* field = bar.findChild<QLineEdit*>();
    QToolButton* search = buttonWithToolTip(bar, QStringLiteral("Buscar"));
    QVERIFY(field != nullptr && search != nullptr);
    search->click();
    field->setText(QStringLiteral("agente"));

    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(field, &escape);

    QVERIFY(field->isHidden());
    QVERIFY(!search->isHidden());
    QVERIFY(field->text().isEmpty());
}

void TstTopBar::resizerLeavesCursorAloneInCenter()
{
    QWidget window;
    window.resize(400, 300);
    FramelessResizer resizer(&window);

    window.unsetCursor();
    sendMouseMove(&window, QPoint(200, 150));

    QCOMPARE(window.cursor().shape(), Qt::ArrowCursor);
}

void TstTopBar::resizerShowsResizeCursorOnEdge()
{
    QWidget window;
    window.resize(400, 300);
    FramelessResizer resizer(&window);

    sendMouseMove(&window, QPoint(1, 150));

    QCOMPARE(window.cursor().shape(), Qt::SizeHorCursor);
}

void TstTopBar::resizerSurvivesDestruction()
{
    QWidget window;
    window.resize(400, 300);
    {
        FramelessResizer resizer(&window);
    }
    sendMouseMove(&window, QPoint(1, 150));
    sendMouseMove(&window, QPoint(200, 150));
}

void TstTopBar::grabForReview()
{
    const QByteArray target = qgetenv("BELKA_TOPBAR_SHOT");
    if (target.isEmpty()) {
        QSKIP("BELKA_TOPBAR_SHOT nao definido: a captura de conferencia visual e opcional");
    }

    TopBar bar;
    bar.resize(1400, 40);
    bar.setSpaceName(QStringLiteral("demo-app"));
    bar.setBranch(QStringLiteral("feat/login"));
    bar.setCounts(2, 1, 3);
    bar.show();
    QVERIFY(bar.grab().save(QString::fromUtf8(target)));
}

QTEST_MAIN(TstTopBar)
#include "tst_topbar.moc"
