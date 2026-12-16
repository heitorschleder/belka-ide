#include "server/agentdetector.h"
#include "terminal/pty.h"

#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace belka::server;
using belka::protocol::Status;
using belka::terminal::Pty;

namespace {

QStringList fixtureLines(const char* name)
{
    QFile file(QString(BELKA_FIXTURES_DIR) + QLatin1Char('/') + QLatin1String(name));
    file.open(QIODevice::ReadOnly);
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
}

const QDateTime kStart(QDate(2026, 12, 16), QTime(10, 0, 0), Qt::UTC);

}

class TstAgentDetector : public QObject {
    Q_OBJECT

private slots:
    void fixtureWorking() { QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-working.txt"), Status::Unknown), Status::Working); }
    void fixtureBlocked() { QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-blocked.txt"), Status::Unknown), Status::Blocked); }
    void fixtureIdle() { QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-idle.txt"), Status::Unknown), Status::Idle); }
    void fixtureTrust() { QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-trust.txt"), Status::Idle), Status::Blocked); }

    void transitionWorkingToDoneToIdle()
    {
        QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-working.txt"), Status::Idle), Status::Working);
        QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-idle.txt"), Status::Working), Status::Done);
        QCOMPARE(claudeStatusFromScreen(fixtureLines("claude-idle.txt"), Status::Done), Status::Done);
    }

    void trackerDoneThenMarkSeenIsIdle()
    {
        AgentTracker tracker;
        QCOMPARE(tracker.observe(QStringLiteral("claude"), fixtureLines("claude-working.txt"), kStart).status, Status::Working);
        QCOMPARE(tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart).status, Status::Done);
        tracker.markSeen();
        QCOMPARE(tracker.status(), Status::Idle);
        QCOMPARE(tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart).status, Status::Idle);
    }

    void reportBlockedHoldsForThirtySeconds()
    {
        AgentTracker tracker;
        tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart);
        tracker.report(Status::Blocked, kStart);

        const auto early = tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart.addSecs(10));
        QCOMPARE(early.status, Status::Blocked);

        const auto late = tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart.addSecs(31));
        QCOMPARE(late.status, Status::Done);

        const auto screenAgain = tracker.observe(QStringLiteral("claude"), fixtureLines("claude-blocked.txt"), kStart.addSecs(31));
        QCOMPARE(screenAgain.status, Status::Blocked);
    }

    void markSeenClearsReportedDone()
    {
        AgentTracker tracker;
        tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart);
        tracker.report(Status::Done, kStart);
        tracker.markSeen();
        QCOMPARE(tracker.observe(QStringLiteral("claude"), fixtureLines("claude-idle.txt"), kStart.addSecs(5)).status, Status::Idle);
    }

    void noAgentIsUnknown()
    {
        AgentTracker tracker;
        const auto update = tracker.observe(QStringLiteral("bash"), fixtureLines("claude-working.txt"), kStart);
        QVERIFY(update.agent.isEmpty());
        QCOMPARE(update.status, Status::Unknown);
    }

    void agentForProcess_data()
    {
        QTest::addColumn<QString>("process");
        QTest::addColumn<QString>("agent");
        QTest::newRow("claude") << QStringLiteral("claude") << QStringLiteral("claude");
        QTest::newRow("bash") << QStringLiteral("bash") << QString();
        QTest::newRow("node") << QStringLiteral("node") << QString();
        QTest::newRow("empty") << QString() << QString();
    }

    void agentForProcess()
    {
        QFETCH(QString, process);
        QFETCH(QString, agent);
        QCOMPARE(belka::server::agentForProcess(process), agent);
    }

    void foregroundProcessNameOfSleep()
    {
#if !defined(Q_OS_LINUX) && !defined(Q_OS_MACOS)
        QSKIP("foreground process lookup is implemented for Linux and macOS only");
#else
        Pty pty;
        QVERIFY(pty.start(QStringLiteral("sleep"), {QStringLiteral("5")}, QString(), QSize(80, 24)));
        QTRY_COMPARE_WITH_TIMEOUT(foregroundProcessName(pty.masterFd()), QStringLiteral("sleep"), 3000);
        pty.terminate();
#endif
    }

    void foregroundProcessNameOfNodeRunningClaude()
    {
#if !defined(Q_OS_LINUX)
        QSKIP("command line lookup is implemented for Linux only");
#else
        const QString node = QStandardPaths::findExecutable(QStringLiteral("node"));
        if (node.isEmpty())
            QSKIP("node is not installed");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString script = dir.filePath(QStringLiteral("claude"));
        QFile file(script);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("setTimeout(() => {}, 5000);\n");
        file.close();

        Pty pty;
        QVERIFY(pty.start(node, {script}, QString(), QSize(80, 24)));
        QTRY_COMPARE_WITH_TIMEOUT(foregroundProcessName(pty.masterFd()), QStringLiteral("claude"), 3000);
        pty.terminate();
#endif
    }
};

QTEST_GUILESS_MAIN(TstAgentDetector)
#include "tst_agentdetector.moc"
