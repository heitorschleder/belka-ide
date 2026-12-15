#include "review/commentpopover.h"
#include "review/reviewsession.h"
#include "review/sendreviewdialog.h"

#include <QDir>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

namespace belka::review {

namespace {

void fillTwoComments(ReviewSession& session)
{
    session.add(QStringLiteral("p1"), QStringLiteral("src/a.cpp"), 3, QStringLiteral("int a = 1;"),
                QStringLiteral("Use constante."));
    session.add(QStringLiteral("p1"), QStringLiteral("src/b.cpp"), 0, QStringLiteral("#include <x>"),
                QStringLiteral("Remova include."));
}

QPushButton* findButton(QWidget* parent, const QString& text)
{
    for (QPushButton* button : parent->findChildren<QPushButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

}

class TstReviewUi : public QObject {
    Q_OBJECT

private slots:
    void popoverSubmitsComment();
    void popoverDisablesSubmitWhenEmpty();
    void dialogSendsToAgentWhenFree();
    void dialogForcesPullRequestWhenAgentBlocked();
    void dialogSavesScreenshots();
};

void TstReviewUi::popoverSubmitsComment()
{
    CommentPopover popover;
    popover.open(QStringLiteral("src/a.cpp"), 3, QStringLiteral("int a = 1;"), QPoint(10, 10));

    QSignalSpy spy(&popover, &CommentPopover::submitted);
    popover.setText(QStringLiteral("ok"));
    QPushButton* submit = findButton(&popover, QStringLiteral("Adicionar à revisão"));
    QVERIFY(submit);
    QVERIFY(submit->isEnabled());
    submit->click();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), QStringLiteral("src/a.cpp"));
    QCOMPARE(spy.first().at(1).toInt(), 3);
    QCOMPARE(spy.first().at(2).toString(), QStringLiteral("int a = 1;"));
    QCOMPARE(spy.first().at(3).toString(), QStringLiteral("ok"));
}

void TstReviewUi::popoverDisablesSubmitWhenEmpty()
{
    CommentPopover popover;
    popover.open(QStringLiteral("src/a.cpp"), 0, {}, QPoint(0, 0));

    QPushButton* submit = findButton(&popover, QStringLiteral("Adicionar à revisão"));
    QVERIFY(submit);
    QVERIFY(!submit->isEnabled());

    popover.setText(QStringLiteral("   "));
    QVERIFY(!submit->isEnabled());

    popover.setText(QStringLiteral("agora sim"));
    QVERIFY(submit->isEnabled());
}

void TstReviewUi::dialogSendsToAgentWhenFree()
{
    ReviewSession session;
    fillTwoComments(session);
    SendReviewDialog dialog(session, QStringLiteral("p1"), QStringLiteral("claude"), false);

    QCOMPARE(dialog.destination(), SendReviewDialog::Destination::Agent);
    QCOMPARE(dialog.previewText(), session.agentPrompt(QStringLiteral("p1")));
    QVERIFY(dialog.canSend());
}

void TstReviewUi::dialogForcesPullRequestWhenAgentBlocked()
{
    ReviewSession session;
    fillTwoComments(session);
    SendReviewDialog dialog(session, QStringLiteral("p1"), QStringLiteral("claude"), true);

    QCOMPARE(dialog.destination(), SendReviewDialog::Destination::PullRequest);
    QVERIFY(!dialog.canSend());

    dialog.setPullRequestNumber(5);
    QVERIFY(dialog.canSend());

    dialog.setDestination(SendReviewDialog::Destination::Agent);
    QVERIFY(!dialog.canSend());
}

void TstReviewUi::dialogSavesScreenshots()
{
    const QByteArray outputDir = qgetenv("BELKA_REVIEW_SHOTS_DIR");
    if (outputDir.isEmpty())
        QSKIP("defina BELKA_REVIEW_SHOTS_DIR para gravar as capturas");

    ReviewSession session;
    fillTwoComments(session);

    CommentPopover popover;
    popover.open(QStringLiteral("src/a.cpp"), 3, QStringLiteral("int a = 1;"), QPoint(40, 40));
    popover.setText(QStringLiteral("Use constante em vez de literal."));
    QVERIFY(popover.grab().save(QDir(QString::fromUtf8(outputDir)).filePath(QStringLiteral("10-popover.png"))));

    SendReviewDialog dialog(session, QStringLiteral("p1"), QStringLiteral("claude"), true);
    dialog.setPullRequestNumber(5);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QVERIFY(dialog.grab().save(QDir(QString::fromUtf8(outputDir)).filePath(QStringLiteral("10-dialog.png"))));
}

}

QTEST_MAIN(belka::review::TstReviewUi)
#include "tst_reviewui.moc"
