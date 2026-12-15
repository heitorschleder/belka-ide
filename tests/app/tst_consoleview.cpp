#include "consoleview.h"

#include "herdr/herdrtypes.h"

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabBar>
#include <QTest>

namespace herdr = belka::herdr;
using belka::app::ConsoleView;

namespace {

herdr::Workspace makeWorkspace(const QString& id, const QString& label, int number, bool focused,
                               herdr::AgentStatus status)
{
    herdr::Workspace ws;
    ws.id = id;
    ws.label = label;
    ws.number = number;
    ws.focused = focused;
    ws.status = status;
    return ws;
}

herdr::Agent makeAgent(const QString& pane, const QString& ws, const QString& title, herdr::AgentStatus status)
{
    herdr::Agent agent;
    agent.paneId = pane;
    agent.workspaceId = ws;
    agent.tabId = ws + QStringLiteral(":t1");
    agent.agent = QStringLiteral("claude");
    agent.title = title;
    agent.cwd = QStringLiteral("/work/") + ws;
    agent.status = status;
    return agent;
}

herdr::Snapshot makeSnapshot(bool withBeta = true)
{
    herdr::Snapshot snapshot;
    snapshot.workspaces = {
        makeWorkspace(QStringLiteral("w1"), QStringLiteral("demo-app"), 1, true, herdr::AgentStatus::Working),
        makeWorkspace(QStringLiteral("w2"), QStringLiteral("docs-site"), 2, false, herdr::AgentStatus::Blocked),
    };
    snapshot.agents = {
        makeAgent(QStringLiteral("w1:p1"), QStringLiteral("w1"), QStringLiteral("alpha"),
                  herdr::AgentStatus::Working),
    };
    if (withBeta) {
        snapshot.agents.append(makeAgent(QStringLiteral("w1:p2"), QStringLiteral("w1"), QStringLiteral("beta"),
                                         herdr::AgentStatus::Done));
    }
    snapshot.agents.append(makeAgent(QStringLiteral("w2:p1"), QStringLiteral("w2"), QStringLiteral("delta"),
                                     herdr::AgentStatus::Blocked));
    return snapshot;
}

QLabel* findLabel(QWidget* root, const QString& prefix)
{
    for (QLabel* label : root->findChildren<QLabel*>()) {
        if (label->text().startsWith(prefix))
            return label;
    }
    return nullptr;
}

}

class TestConsoleView : public QObject {
    Q_OBJECT

private slots:
    void initialSelection();
    void selectWorkspaceSwitchesTabsAndBanner();
    void selectAgentAcrossWorkspaces();
    void reviewBarAndButton();
    void blockedBannerFollowsStatus();
    void snapshotWithoutCurrentPane();
};

void TestConsoleView::initialSelection()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    QCOMPARE(view.currentWorkspaceId(), QStringLiteral("w1"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));

    auto* tabs = view.findChild<QTabBar*>();
    QVERIFY(tabs);
    QCOMPARE(tabs->count(), 3);
    QCOMPARE(tabs->tabText(0), QStringLiteral("alpha"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("beta"));
    QCOMPARE(tabs->tabText(2), QStringLiteral("Term"));
}

void TestConsoleView::selectWorkspaceSwitchesTabsAndBanner()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    auto* tabs = view.findChild<QTabBar*>();

    QSignalSpy workspaceSpy(&view, &ConsoleView::currentWorkspaceChanged);
    view.selectWorkspace(QStringLiteral("w2"));

    QCOMPARE(workspaceSpy.count(), 1);
    QCOMPARE(workspaceSpy.first().first().toString(), QStringLiteral("w2"));
    QCOMPARE(tabs->count(), 2);
    QCOMPARE(tabs->tabText(0), QStringLiteral("delta"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Term"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w2:p1"));

    QLabel* banner = findLabel(&view, QStringLiteral("Agente aguardando"));
    QVERIFY(banner);
    QVERIFY(banner->isVisibleTo(&view));
}

void TestConsoleView::selectAgentAcrossWorkspaces()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.selectWorkspace(QStringLiteral("w2"));

    QSignalSpy agentSpy(&view, &ConsoleView::currentAgentChanged);
    view.selectAgent(QStringLiteral("w1:p2"));

    QCOMPARE(view.currentWorkspaceId(), QStringLiteral("w1"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p2"));
    QCOMPARE(agentSpy.count(), 1);
    QCOMPARE(agentSpy.first().first().toString(), QStringLiteral("w1:p2"));
}

void TestConsoleView::reviewBarAndButton()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    view.setChangeCounts({{QStringLiteral("w1:p2"), 3}});
    view.selectAgent(QStringLiteral("w1:p2"));

    QLabel* label = findLabel(&view, QStringLiteral("3 arquivos alterados"));
    QVERIFY(label);
    QVERIFY(label->isVisibleTo(&view));

    auto* button = view.findChild<QPushButton*>();
    QVERIFY(button);
    QSignalSpy reviewSpy(&view, &ConsoleView::reviewRequested);
    QTest::mouseClick(button, Qt::LeftButton);

    QCOMPARE(reviewSpy.count(), 1);
    QCOMPARE(reviewSpy.first().first().toString(), QStringLiteral("w1:p2"));
}

void TestConsoleView::blockedBannerFollowsStatus()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.selectAgent(QStringLiteral("w1:p2"));

    QLabel* banner = findLabel(&view, QStringLiteral("Agente aguardando"));
    QVERIFY(banner);
    QVERIFY(!banner->isVisibleTo(&view));

    view.setAgentStatus(QStringLiteral("w1:p2"), herdr::AgentStatus::Blocked);
    QVERIFY(banner->isVisibleTo(&view));

    view.setAgentStatus(QStringLiteral("w1:p2"), herdr::AgentStatus::Idle);
    QVERIFY(!banner->isVisibleTo(&view));
}

void TestConsoleView::snapshotWithoutCurrentPane()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.selectAgent(QStringLiteral("w1:p2"));

    view.setSnapshot(makeSnapshot(false));

    QCOMPARE(view.currentWorkspaceId(), QStringLiteral("w1"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));
}

QTEST_MAIN(TestConsoleView)
#include "tst_consoleview.moc"
