#include "app/newagentdialog.h"

#include <QDir>
#include <QTest>

using namespace belka::app;
namespace herdr = belka::herdr;

class TstNewAgentDialog : public QObject {
    Q_OBJECT

private slots:
    void tabCreateArgsUseNoFocusAndLabel();
    void agentStartArgsPointAtPane();
    void paneIdFromTabCreateOutput();
    void paneIdFromTabCreateRejectsOtherOutput();
    void defaultFolderUsesFirstAgentCwd();
    void defaultFolderFallsBackToHome();
    void agentKindsIncludeClaudeFirst();
};

void TstNewAgentDialog::tabCreateArgsUseNoFocusAndLabel()
{
    const QStringList args = newagent::tabCreateArgs(QStringLiteral("w13"), QStringLiteral("/work/app"), QStringLiteral("Revisão"));
    QCOMPARE(args, (QStringList{QStringLiteral("tab"), QStringLiteral("create"), QStringLiteral("--workspace"),
                                QStringLiteral("w13"), QStringLiteral("--cwd"), QStringLiteral("/work/app"),
                                QStringLiteral("--label"), QStringLiteral("Revisão"), QStringLiteral("--no-focus")}));
}

void TstNewAgentDialog::agentStartArgsPointAtPane()
{
    const QStringList args = newagent::agentStartArgs(QStringLiteral("Ana"), QStringLiteral("codex"), QStringLiteral("w13-2"));
    QCOMPARE(args, (QStringList{QStringLiteral("agent"), QStringLiteral("start"), QStringLiteral("Ana"),
                                QStringLiteral("--kind"), QStringLiteral("codex"), QStringLiteral("--pane"),
                                QStringLiteral("w13-2")}));
}

void TstNewAgentDialog::paneIdFromTabCreateOutput()
{
    const QByteArray output =
        R"({"type":"tab_created","tab":{"tab_id":"w13:t3","workspace_id":"w13","number":3,"label":"Ana",)"
        R"("focused":false,"pane_count":1,"agent_status":"unknown"},"root_pane":{"pane_id":"w13:p7","tab_id":"w13:t3"}})";
    QCOMPARE(newagent::paneIdFromTabCreate(output), QStringLiteral("w13:p7"));
}

void TstNewAgentDialog::paneIdFromTabCreateRejectsOtherOutput()
{
    QVERIFY(newagent::paneIdFromTabCreate("").isEmpty());
    QVERIFY(newagent::paneIdFromTabCreate("aba criada").isEmpty());
    QVERIFY(newagent::paneIdFromTabCreate(R"({"type":"tab_created","tab":{}})").isEmpty());
}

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

QTEST_MAIN(TstNewAgentDialog)
#include "tst_newagentdialog.moc"
