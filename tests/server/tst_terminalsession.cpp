#include "server/terminalsession.h"

#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

using namespace belka::server;

class TstTerminalSession : public QObject {
    Q_OBJECT

private slots:
    void foregroundCwdFollowsCd();
    void foregroundCwdIsEmptyAfterExit();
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

QTEST_GUILESS_MAIN(TstTerminalSession)
#include "tst_terminalsession.moc"
