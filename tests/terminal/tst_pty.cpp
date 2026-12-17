#include "terminal/pty.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>

#include <csignal>
#include <sys/types.h>

using belka::terminal::Pty;

class TstPty : public QObject {
    Q_OBJECT

private slots:
    void echoPrintsOutputAndExitsZero();
    void exitCodeIsForwarded();
    void windowSizeReachesChild();
    void catEchoesWriteAndTerminates();
    void largeWriteToBusyChildIsDeliveredWithoutBlocking();
    void bulkOutputIsDrainedBeforeFinished();
    void destroyDoesNotWaitForChildIgnoringSigterm();
    void destroyAfterExitDoesNotBlock();
    void finishedWithChildStillAliveReportsUnknownExit();
    void childEnvironmentDropsAppImageVariables();
};

namespace {

bool hasVariable(const QByteArray& output, const char* key)
{
    const QByteArray prefix = QByteArray(key) + '=';
    for (const QByteArray& line : output.split('\n')) {
        if (line.trimmed().startsWith(prefix))
            return true;
    }
    return false;
}

struct EnvironmentGuard {
    ~EnvironmentGuard()
    {
        for (const char* key : {"APPIMAGE", "APPDIR", "ARGV0", "OWD", "BELKA_TEST_KEEP"})
            qunsetenv(key);
    }
};

}

void TstPty::echoPrintsOutputAndExitsZero()
{
    Pty pty;
    QByteArray output;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/bin/echo"), QStringList {QStringLiteral("hello")}, QString(), QSize(80, 24)));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(output.contains("hello"));
    QCOMPARE(finished.at(0).at(0).toInt(), 0);
}

void TstPty::exitCodeIsForwarded()
{
    Pty pty;
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("exit 3")}, QString(), QSize(80, 24)));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toInt(), 3);
}

void TstPty::windowSizeReachesChild()
{
    Pty pty;
    QByteArray output;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("stty size")}, QString(), QSize(100, 30)));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(output.contains("30 100"));
}

void TstPty::catEchoesWriteAndTerminates()
{
    Pty pty;
    QByteArray output;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/bin/cat"), {}, QString(), QSize(80, 24)));
    QVERIFY(pty.isRunning());
    pty.write("ping\n");
    QTRY_VERIFY(output.contains("ping"));

    pty.terminate();
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(!pty.isRunning());
}

void TstPty::largeWriteToBusyChildIsDeliveredWithoutBlocking()
{
    Pty pty;
    QByteArray output;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QSignalSpy finished(&pty, &Pty::finished);

    const QString script = QStringLiteral("stty raw -echo; echo READY; sleep 3; head -c 200000 | wc -c");
    QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), script}, QString(), QSize(80, 24)));
    QTRY_VERIFY(output.contains("READY"));

    QElapsedTimer clock;
    clock.start();
    pty.write(QByteArray(200000, 'x'));
    QVERIFY(clock.elapsed() < 1000);

    QTRY_VERIFY_WITH_TIMEOUT(output.contains("200000"), 30000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
}

void TstPty::bulkOutputIsDrainedBeforeFinished()
{
    Pty pty;
    QByteArray output;
    QByteArray outputAtFinish;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QObject::connect(&pty, &Pty::finished, [&] { outputAtFinish = output; });
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("seq 1 20000")}, QString(), QSize(80, 24)));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(outputAtFinish.trimmed().endsWith("20000"));
}

void TstPty::destroyDoesNotWaitForChildIgnoringSigterm()
{
    QElapsedTimer timer;
    {
        Pty pty;
        QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("trap \"\" TERM; sleep 30")}, QString(), QSize(80, 24)));
        QVERIFY(pty.isRunning());
        timer.start();
    }
    QVERIFY(timer.elapsed() < 1000);
}

void TstPty::destroyAfterExitDoesNotBlock()
{
    QElapsedTimer timer;
    {
        Pty pty;
        QSignalSpy finished(&pty, &Pty::finished);
        QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("exit 0")}, QString(), QSize(80, 24)));
        QTRY_COMPARE(finished.count(), 1);
        timer.start();
    }
    QVERIFY(timer.elapsed() < 1000);
}

void TstPty::finishedWithChildStillAliveReportsUnknownExit()
{
#ifdef __APPLE__
    QSKIP("macOS keeps the pty open while the session leader lives, so there is no EOF with the child alive");
#endif
    Pty pty;
    QSignalSpy finished(&pty, &Pty::finished);
    QVERIFY(pty.start(QStringLiteral("/bin/sh"), QStringList {QStringLiteral("-c"), QStringLiteral("exec 0<&- 1>&- 2>&-; exec sleep 30")}, QString(), QSize(80, 24)));

    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.at(0).at(0).toInt(), -1);
    ::kill(static_cast<pid_t>(pty.pid()), SIGKILL);
}

void TstPty::childEnvironmentDropsAppImageVariables()
{
    EnvironmentGuard guard;
    qputenv("APPIMAGE", "/tmp/Belka_IDE.AppImage");
    qputenv("APPDIR", "/tmp/.mount_Belka");
    qputenv("ARGV0", "belka-ide");
    qputenv("OWD", "/home/someone");
    qputenv("BELKA_TEST_KEEP", "yes");

    Pty pty;
    QByteArray output;
    QObject::connect(&pty, &Pty::dataReceived, [&output](const QByteArray& chunk) { output += chunk; });
    QSignalSpy finished(&pty, &Pty::finished);

    QVERIFY(pty.start(QStringLiteral("/usr/bin/env"), {}, QString(), QSize(80, 24)));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(hasVariable(output, "BELKA_TEST_KEEP"));
    QVERIFY(!hasVariable(output, "APPIMAGE"));
    QVERIFY(!hasVariable(output, "APPDIR"));
    QVERIFY(!hasVariable(output, "ARGV0"));
    QVERIFY(!hasVariable(output, "OWD"));
}

QTEST_GUILESS_MAIN(TstPty)
#include "tst_pty.moc"
