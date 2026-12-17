#include "server/terminalsession.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTest>

using namespace belka::server;

class TstTerminalSession : public QObject {
    Q_OBJECT

private slots:
    void foregroundCwdFollowsCd();
    void foregroundCwdIsEmptyAfterExit();
    void resizeRepaintsAttachedClients();
};

void TstTerminalSession::foregroundCwdFollowsCd()
{
#if !defined(Q_OS_LINUX) && !defined(Q_OS_MACOS)
    QSKIP("foreground directory lookup is implemented for Linux and macOS only");
#else
    TerminalSession session;
    QSignalSpy changed(&session, &TerminalSession::foregroundCwdChanged);
    QVERIFY(session.start({QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("cd /tmp && exec sleep 5")},
                          QString(), QSize(80, 24), {}));
    const QString tmp = QFileInfo(QStringLiteral("/tmp")).canonicalFilePath();
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(session.foregroundCwd()).canonicalFilePath(), tmp, 5000);
    QVERIFY(!changed.isEmpty());
    session.terminate();
#endif
}

void TstTerminalSession::foregroundCwdIsEmptyAfterExit()
{
#if !defined(Q_OS_LINUX) && !defined(Q_OS_MACOS)
    QSKIP("foreground directory lookup is implemented for Linux and macOS only");
#else
    TerminalSession session;
    QVERIFY(session.start({QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("exit 0")}, QString(),
                          QSize(80, 24), {}));
    QSignalSpy exited(&session, &TerminalSession::exited);
    QVERIFY(exited.wait(5000));
    QVERIFY(session.foregroundCwd().isEmpty());
#endif
}

void TstTerminalSession::resizeRepaintsAttachedClients()
{
#if !defined(Q_OS_LINUX) && !defined(Q_OS_MACOS)
    QSKIP("pty sessions are implemented for Linux and macOS only");
#else
    TerminalSession session;
    QVERIFY(session.start({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                           QStringLiteral("printf hello; exec sleep 5")},
                          QString(), QSize(80, 24), {}));
    QTRY_VERIFY_WITH_TIMEOUT(session.readText(24).contains(QStringLiteral("hello")), 5000);

    const QString name = QStringLiteral("belka-session-test-%1").arg(QCoreApplication::applicationPid());
    QLocalServer::removeServer(name);
    QLocalServer server;
    QVERIFY(server.listen(name));
    QLocalSocket client;
    client.connectToServer(name);
    QVERIFY(client.waitForConnected(5000));
    QVERIFY(server.waitForNewConnection(5000));
    session.attach(server.nextPendingConnection(), {});
    QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() > 0, 5000);
    QTest::qWait(50);
    client.readAll();

    session.resize(QSize(100, 30));
    QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() > 0, 5000);
    QTest::qWait(50);
    const QByteArray repaint = client.readAll();
    QVERIFY2(repaint.contains("\x1b[H\x1b[2J"), "resize sem repintura da tela para o cliente");
    QVERIFY(repaint.contains("hello"));
    session.terminate();
#endif
}

QTEST_GUILESS_MAIN(TstTerminalSession)
#include "tst_terminalsession.moc"
