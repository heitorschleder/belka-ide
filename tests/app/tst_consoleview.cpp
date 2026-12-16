#include "consoleview.h"

#include "herdr/herdrtypes.h"
#include "island.h"
#include "theme.h"

#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QTabBar>
#include <QTemporaryDir>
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

private:
    QTemporaryDir m_settingsDir;

private slots:
    void initTestCase();
    void init();
    void initialSelection();
    void selectWorkspaceSwitchesTabsAndBanner();
    void selectAgentAcrossWorkspaces();
    void reviewBarAndButton();
    void blockedBannerFollowsStatus();
    void snapshotWithoutCurrentPane();
    void sidebarCollapseEmitsOnlyOnChange();
    void collapsedSidebarHidesSpaceList();
    void sidebarSplitsSpacesFromAgents();
    void sidebarStateIsRestored();
    void shortcutTogglesSidebar();
    void sidebarSnapshots();
    void sectionHeadersCollapseLists();
    void sectionStateIsRestored();
    void sectionSnapshots();
    void columnsSplitSidebarFromMain();
    void columnsAreIslands();
    void collapseKeepsSidebarWidth();
    void sidebarWidthIsRestored();
    void splitterSnapshot();
    void headerHasNoCollapseButton();
    void headerSeparatorIsThin();
    void spaceBarHasNewSpaceOnly();
    void newSpaceButtonRequestsSpace();
    void fontSizeChangeKeepsConsoleUsable();
    void herdrNotInstalledShowsEmptyState();
    void herdrNotRunningHasNoLink();
    void emptyStateSnapshots();
    void consoleSnapshot28();
};

void TestConsoleView::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void TestConsoleView::init()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.remove(QStringLiteral("console/sidebarCollapsed"));
    settings.remove(QStringLiteral("console/spacesCollapsed"));
    settings.remove(QStringLiteral("console/agentsCollapsed"));
    settings.remove(QStringLiteral("console/sidebarWidth"));
}

void TestConsoleView::initialSelection()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    QCOMPARE(view.currentWorkspaceId(), QStringLiteral("w1"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));

    auto* tabs = view.findChild<QTabBar*>();
    QVERIFY(tabs);
    QCOMPARE(tabs->count(), 4);
    QCOMPARE(tabs->tabText(0), QStringLiteral("alpha"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("beta"));
    QCOMPARE(tabs->tabText(2), QStringLiteral("Term"));
    QCOMPARE(tabs->tabText(3), QStringLiteral("+"));
    QVERIFY(tabs->isTabEnabled(3));

    QSignalSpy newAgentSpy(&view, &ConsoleView::newAgentRequested);
    QSignalSpy agentSpy(&view, &ConsoleView::currentAgentChanged);
    emit tabs->tabBarClicked(3);
    QCOMPARE(newAgentSpy.count(), 1);
    QCOMPARE(newAgentSpy.first().first().toString(), QStringLiteral("w1"));
    QCOMPARE(agentSpy.count(), 0);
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
    QCOMPARE(tabs->count(), 3);
    QCOMPARE(tabs->tabText(0), QStringLiteral("delta"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Term"));
    QCOMPARE(tabs->tabText(2), QStringLiteral("+"));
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

void TestConsoleView::sidebarCollapseEmitsOnlyOnChange()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    QSignalSpy spy(&view, &ConsoleView::sidebarCollapsedChanged);

    QVERIFY(!view.isSidebarCollapsed());
    view.setSidebarCollapsed(true);
    QVERIFY(view.isSidebarCollapsed());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toBool(), true);

    view.setSidebarCollapsed(true);
    QCOMPARE(spy.count(), 1);

    view.setSidebarCollapsed(false);
    QVERIFY(!view.isSidebarCollapsed());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.last().first().toBool(), false);
}

void TestConsoleView::collapsedSidebarHidesSpaceList()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    auto* spaces = view.findChild<QListWidget*>(QStringLiteral("spaceList"));
    QVERIFY(spaces);
    QVERIFY(spaces->isVisibleTo(&view));

    view.setSidebarCollapsed(true);
    QVERIFY(!spaces->isVisibleTo(&view));

    view.setSidebarCollapsed(false);
    QVERIFY(spaces->isVisibleTo(&view));
}

void TestConsoleView::sidebarSplitsSpacesFromAgents()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    auto* split = view.findChild<QSplitter*>(QStringLiteral("sidebarSplit"));
    QVERIFY(split);
    QCOMPARE(split->orientation(), Qt::Vertical);
    QCOMPARE(split->count(), 2);
    QVERIFY(split->isAncestorOf(view.findChild<QListWidget*>(QStringLiteral("spaceList"))));
    QVERIFY(split->isAncestorOf(view.findChild<QListWidget*>(QStringLiteral("agentList"))));
}

void TestConsoleView::sidebarStateIsRestored()
{
    {
        QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
        settings.setValue(QStringLiteral("console/sidebarCollapsed"), true);
    }

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    QVERIFY(view.isSidebarCollapsed());
    QVERIFY(!view.findChild<QListWidget*>(QStringLiteral("spaceList"))->isVisibleTo(&view));

    view.setSidebarCollapsed(false);
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QVERIFY(!settings.value(QStringLiteral("console/sidebarCollapsed")).toBool());
}

void TestConsoleView::shortcutTogglesSidebar()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowActive(&view));

    QTest::keyClick(&view, Qt::Key_B, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(view.isSidebarCollapsed());

    QTest::keyClick(&view, Qt::Key_B, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(!view.isSidebarCollapsed());
}

void TestConsoleView::sidebarSnapshots()
{
    const QString dir = qEnvironmentVariable("BELKA_SNAPSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("defina BELKA_SNAPSHOT_DIR para gerar os PNGs da lateral");

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    view.setSidebarCollapsed(false);
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("14-sidebar-aberta.png"))));

    view.setSidebarCollapsed(true);
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("14-sidebar-fechada.png"))));
}

void TestConsoleView::sectionHeadersCollapseLists()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* agents = view.findChild<QListWidget*>(QStringLiteral("agentList"));
    auto* spaces = view.findChild<QListWidget*>(QStringLiteral("spaceList"));
    auto* agentsHeader = view.findChild<QWidget*>(QStringLiteral("agentsSection"));
    auto* spacesHeader = view.findChild<QWidget*>(QStringLiteral("spacesSection"));
    QVERIFY(agentsHeader && spacesHeader);

    QVERIFY(agents->isVisibleTo(&view));
    QTest::mouseClick(agentsHeader, Qt::LeftButton);
    QVERIFY(!agents->isVisibleTo(&view));
    QTest::mouseClick(agentsHeader, Qt::LeftButton);
    QVERIFY(agents->isVisibleTo(&view));

    QVERIFY(spaces->isVisibleTo(&view));
    QTest::mouseClick(spacesHeader, Qt::LeftButton);
    QVERIFY(!spaces->isVisibleTo(&view));
    QVERIFY(!view.findChild<QWidget*>(QStringLiteral("sidebarFooter"))->isVisibleTo(&view));
    QTest::mouseClick(spacesHeader, Qt::LeftButton);
    QVERIFY(spaces->isVisibleTo(&view));
}

void TestConsoleView::sectionStateIsRestored()
{
    {
        QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
        settings.setValue(QStringLiteral("console/agentsCollapsed"), true);
    }

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(!view.findChild<QListWidget*>(QStringLiteral("agentList"))->isVisibleTo(&view));
    QVERIFY(view.findChild<QListWidget*>(QStringLiteral("spaceList"))->isVisibleTo(&view));

    QTest::mouseClick(view.findChild<QWidget*>(QStringLiteral("agentsSection")), Qt::LeftButton);
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QVERIFY(!settings.value(QStringLiteral("console/agentsCollapsed")).toBool());
}

void TestConsoleView::columnsSplitSidebarFromMain()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* columns = view.findChild<QSplitter*>(QStringLiteral("consoleColumns"));
    QVERIFY(columns);
    QCOMPARE(columns->orientation(), Qt::Horizontal);
    QCOMPARE(columns->count(), 2);
    QCOMPARE(columns->sizes().first(), 290);
}

void TestConsoleView::columnsAreIslands()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* columns = view.findChild<QSplitter*>(QStringLiteral("consoleColumns"));
    QVERIFY(columns);
    for (int i = 0; i < columns->count(); ++i)
        QVERIFY(qobject_cast<belka::app::Island*>(columns->widget(i)));
    QVERIFY(view.findChild<QTabBar*>());
    QVERIFY(view.findChild<QLabel*>(QStringLiteral("islandTitle")));
}

void TestConsoleView::collapseKeepsSidebarWidth()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* columns = view.findChild<QSplitter*>(QStringLiteral("consoleColumns"));
    QVERIFY(columns);
    columns->setSizes({360, columns->width() - 360 - columns->handleWidth()});
    emit columns->splitterMoved(360, 1);

    view.setSidebarCollapsed(true);
    QTest::qWait(20);
    QVERIFY(qAbs(columns->sizes().first() - 28) <= 2);
    QCOMPARE(columns->handleWidth(), belka::theme::islandGap);
    QVERIFY(columns->handle(1)->testAttribute(Qt::WA_TransparentForMouseEvents));

    view.setSidebarCollapsed(false);
    QTest::qWait(20);
    QVERIFY(qAbs(columns->sizes().first() - 360) <= 2);
    QCOMPARE(columns->handleWidth(), belka::theme::islandGap);
    QVERIFY(!columns->handle(1)->testAttribute(Qt::WA_TransparentForMouseEvents));
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(settings.value(QStringLiteral("console/sidebarWidth")).toInt(), 360);
}

void TestConsoleView::sidebarWidthIsRestored()
{
    {
        QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
        settings.setValue(QStringLiteral("console/sidebarWidth"), 340);
    }

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* columns = view.findChild<QSplitter*>(QStringLiteral("consoleColumns"));
    QVERIFY(columns);
    QVERIFY(qAbs(columns->sizes().first() - 340) <= 2);
}

void TestConsoleView::splitterSnapshot()
{
    const QString dir = qEnvironmentVariable("BELKA_SNAPSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("defina BELKA_SNAPSHOT_DIR para gerar o PNG da divisão");

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("21-console-splitter.png"))));
}

void TestConsoleView::sectionSnapshots()
{
    const QString dir = qEnvironmentVariable("BELKA_SNAPSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("defina BELKA_SNAPSHOT_DIR para gerar os PNGs das seções");

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("17-normal.png"))));

    QTest::mouseClick(view.findChild<QWidget*>(QStringLiteral("agentsSection")), Qt::LeftButton);
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("17-agents-recolhido.png"))));
}

void TestConsoleView::headerHasNoCollapseButton()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    for (QToolButton* button : view.findChildren<QToolButton*>()) {
        QVERIFY(button->toolTip() != QStringLiteral("Esconder lista (Ctrl+Shift+B)"));
    }
    QVERIFY(findLabel(&view, QStringLiteral("menu")) == nullptr);

    view.setSidebarCollapsed(true);
    QVERIFY(view.isSidebarCollapsed());
    bool hasExpand = false;
    for (QToolButton* button : view.findChildren<QToolButton*>()) {
        if (button->toolTip() == QStringLiteral("Mostrar lista (Ctrl+Shift+B)"))
            hasExpand = true;
    }
    QVERIFY(hasExpand);
}

void TestConsoleView::headerSeparatorIsThin()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    auto* separator = view.findChild<QWidget*>(QStringLiteral("headerSeparator"));
    QVERIFY(separator);
    QCOMPARE(separator->maximumHeight(), 1);
}

void TestConsoleView::spaceBarHasNewSpaceOnly()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    QVERIFY(findLabel(&view, QStringLiteral("novo")) == nullptr);
    QVERIFY(findLabel(&view, QStringLiteral("menu")) == nullptr);
    auto* button = view.findChild<QToolButton*>(QStringLiteral("newSpaceButton"));
    QVERIFY(button);
    QCOMPARE(button->text(), QStringLiteral("+ Novo space"));
}

void TestConsoleView::newSpaceButtonRequestsSpace()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());

    auto* button = view.findChild<QToolButton*>(QStringLiteral("newSpaceButton"));
    QVERIFY(button);
    QSignalSpy spy(&view, &ConsoleView::newSpaceRequested);
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(spy.count(), 1);
}

void TestConsoleView::fontSizeChangeKeepsConsoleUsable()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.selectAgent(QStringLiteral("w1:p2"));

    emit belka::theme::ThemeNotifier::instance()->fontSizeChanged();

    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p2"));
    auto* tabs = view.findChild<QTabBar*>();
    QVERIFY(tabs);
    QCOMPARE(tabs->tabText(0), QStringLiteral("alpha"));
    QVERIFY(view.findChild<QToolButton*>(QStringLiteral("newSpaceButton"))->font().pointSize() > 0);
}

void TestConsoleView::herdrNotInstalledShowsEmptyState()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setHerdrState(ConsoleView::HerdrState::NotInstalled);

    QLabel* title = findLabel(&view, QStringLiteral("O herdr não está instalado"));
    QVERIFY(title);
    QVERIFY(title->isVisibleTo(&view));
    auto* button = view.findChild<QPushButton*>(QStringLiteral("herdrLinkButton"));
    QVERIFY(button);
    QVERIFY(button->isVisibleTo(&view));
    QCOMPARE(button->text(), QStringLiteral("Abrir herdr.dev"));

    view.setHerdrState(ConsoleView::HerdrState::Connected);
    QVERIFY(!title->isVisibleTo(&view));
    QVERIFY(!button->isVisibleTo(&view));
}

void TestConsoleView::herdrNotRunningHasNoLink()
{
    ConsoleView view;
    view.setAttachEnabled(false);
    view.setHerdrState(ConsoleView::HerdrState::NotRunning);

    QLabel* title = findLabel(&view, QStringLiteral("O herdr não está rodando"));
    QVERIFY(title);
    QVERIFY(title->isVisibleTo(&view));
    auto* button = view.findChild<QPushButton*>(QStringLiteral("herdrLinkButton"));
    QVERIFY(button);
    QVERIFY(!button->isVisibleTo(&view));
}

void TestConsoleView::emptyStateSnapshots()
{
    const QString dir = qEnvironmentVariable("BELKA_SNAPSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("defina BELKA_SNAPSHOT_DIR para gerar os PNGs do estado sem herdr");

    const struct {
        ConsoleView::HerdrState state;
        QString file;
    } cases[] = {
        {ConsoleView::HerdrState::NotInstalled, QStringLiteral("34-sem-herdr.png")},
        {ConsoleView::HerdrState::NotRunning, QStringLiteral("34-herdr-parado.png")},
    };
    for (const auto& c : cases) {
        ConsoleView view;
        view.setAttachEnabled(false);
        view.setHerdrState(c.state);
        view.resize(1200, 700);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTest::qWait(50);
        QVERIFY(view.grab().save(QDir(dir).filePath(c.file)));
    }
}

void TestConsoleView::consoleSnapshot28()
{
    const QString dir = qEnvironmentVariable("BELKA_SNAPSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("defina BELKA_SNAPSHOT_DIR para gerar o PNG do Console");

    ConsoleView view;
    view.setAttachEnabled(false);
    view.setSnapshot(makeSnapshot());
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(50);
    QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("28-console.png"))));
}

QTEST_MAIN(TestConsoleView)
#include "tst_consoleview.moc"
