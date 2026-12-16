#include "app/newagentdialog.h"

#include <QDir>
#include <QTest>

using namespace belka::app;
namespace herdr = belka::herdr;

class TstNewAgentDialog : public QObject {
    Q_OBJECT

private slots:
    void defaultFolderUsesFirstAgentCwd();
    void defaultFolderFallsBackToHome();
    void agentKindsIncludeClaudeFirst();
};

void TstNewAgentDialog::defaultFolderUsesFirstAgentCwd()
{
    herdr::Snapshot snapshot;
    herdr::Agent other;
    other.paneId = QStringLiteral("w2:p1");
    other.workspaceId = QStringLiteral("w2");
    other.cwd = QStringLiteral("/elsewhere");
    herdr::Agent noCwd;
    noCwd.paneId = QStringLiteral("w1:p1");
    noCwd.workspaceId = QStringLiteral("w1");
    herdr::Agent mine;
    mine.paneId = QStringLiteral("w1:p2");
    mine.workspaceId = QStringLiteral("w1");
    mine.cwd = QStringLiteral("/work/app");
    snapshot.agents = {other, noCwd, mine};
    QCOMPARE(newagent::defaultFolder(snapshot, QStringLiteral("w1")), QStringLiteral("/work/app"));
}

void TstNewAgentDialog::defaultFolderFallsBackToHome()
{
    herdr::Snapshot snapshot;
    QCOMPARE(newagent::defaultFolder(snapshot, QStringLiteral("w9")), QDir::homePath());
}

void TstNewAgentDialog::agentKindsIncludeClaudeFirst()
{
    const QStringList kinds = newagent::agentKinds();
    QCOMPARE(kinds.first(), QStringLiteral("claude"));
    QVERIFY(kinds.contains(QStringLiteral("amp")));
}

QTEST_GUILESS_MAIN(TstNewAgentDialog)
#include "tst_newagentdialog.moc"
