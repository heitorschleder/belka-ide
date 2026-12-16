#include "backend/belkabackend.h"
#include "protocol/protocol.h"
#include "server/controlserver.h"
#include "server/serverstate.h"
#include "terminal/pty.h"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#define BELKA_STRINGIFY_(value) #value
#define BELKA_STRINGIFY(value) BELKA_STRINGIFY_(value)

using namespace belka;

namespace {

struct Fixture {
    Fixture()
        : socketPath(dir.path() + QStringLiteral("/run/belka.sock")),
          dataDir(dir.path() + QStringLiteral("/data")),
          workDir(dir.path() + QStringLiteral("/work"))
    {
        QDir().mkpath(workDir);
        qputenv("BELKA_SOCKET_PATH", socketPath.toLocal8Bit());
        qputenv("BELKA_DATA_DIR", dataDir.toLocal8Bit());
        qputenv("SHELL", "/bin/sh");
        state = std::make_unique<server::ServerState>(dataDir, socketPath);
        server = std::make_unique<server::ControlServer>(state.get());
        QString error;
        started = state->isReady() && server->start(socketPath, &error);
        agentBackend = std::make_unique<backend::BelkaBackend>();
        agentBackend->start();
    }

    QTemporaryDir dir;
    QString socketPath;
    QString dataDir;
    QString workDir;
    std::unique_ptr<server::ServerState> state;
    std::unique_ptr<server::ControlServer> server;
    std::unique_ptr<backend::BelkaBackend> agentBackend;
    bool started = false;
};

void createSpaceThrough(backend::BelkaBackend& agentBackend, const QString& cwd, QString& spaceId)
{
    agentBackend.createSpace(QStringLiteral("demo"), cwd, [&spaceId](bool ok, const QString& id, const QString&) {
        if (ok) {
            spaceId = id;
        }
    });
    QVERIFY(QTest::qWaitFor([&spaceId] { return !spaceId.isEmpty(); }, 5000));
}

void createShellThrough(backend::BelkaBackend& agentBackend, const QString& spaceId, QString& paneId)
{
    agentBackend.createTerminal(spaceId, QStringLiteral("sh"), QString(), QString(),
                                [&paneId](bool ok, const QString& id, const QString&) {
                                    if (ok) {
                                        paneId = id;
                                    }
                                });
    QVERIFY(QTest::qWaitFor([&paneId] { return !paneId.isEmpty(); }, 5000));
}

}

class TstBelkaBackend : public QObject {
    Q_OBJECT

private slots:
    void connectsWithEmptySnapshot();
    void createSpaceAppearsInSnapshot();
    void shellTerminalHasNoAgent();
    void renameTerminalUpdatesTitle();
    void promptIsRefusedWhenAgentBlocked();
    void attachCommandConnectsTerminalToServer();
    void closeTerminalRemovesFromSnapshot();
    void closeSpaceRemovesSpaceAndTerminals();
    void setTerminalPermissionsUpdatesSnapshot();
    void restartTerminalRevivesDeadTerminal();
    void agentCwdFollowsForegroundDirectory();
    void configureSpaceUpdatesWorkspacePatterns();
    void notesRoundTripThroughServer();
};

void TstBelkaBackend::connectsWithEmptySnapshot()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QSignalSpy snapshots(fixture.agentBackend.get(), &backend::AgentBackend::snapshotChanged);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QTRY_VERIFY(snapshots.count() >= 1);
    QVERIFY(fixture.agentBackend->snapshot().workspaces.isEmpty());
    QVERIFY(fixture.agentBackend->snapshot().agents.isEmpty());
}

void TstBelkaBackend::createSpaceAppearsInSnapshot()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QTRY_COMPARE(fixture.agentBackend->snapshot().workspaces.size(), 1);
    const herdr::Workspace& workspace = fixture.agentBackend->snapshot().workspaces.first();
    QCOMPARE(workspace.id, spaceId);
    QCOMPARE(workspace.label, QStringLiteral("demo"));
}

void TstBelkaBackend::shellTerminalHasNoAgent()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);
    QTRY_COMPARE(fixture.agentBackend->snapshot().agents.size(), 1);
    const herdr::Agent& agent = fixture.agentBackend->snapshot().agents.first();
    QCOMPARE(agent.paneId, paneId);
    QCOMPARE(agent.workspaceId, spaceId);
    QVERIFY(agent.agent.isEmpty());
    QCOMPARE(agent.title, QStringLiteral("sh"));
}

void TstBelkaBackend::renameTerminalUpdatesTitle()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);

    bool renamed = false;
    fixture.agentBackend->renameTerminal(paneId, QStringLiteral("novo nome"),
                                         [&renamed](bool ok, const QString&, const QString&) { renamed = ok; });
    QTRY_VERIFY(renamed);
    QTRY_COMPARE(fixture.agentBackend->snapshot().agents.first().title, QStringLiteral("novo nome"));
}

void TstBelkaBackend::promptIsRefusedWhenAgentBlocked()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    const auto space = fixture.state->createSpace(QStringLiteral("demo"), fixture.workDir);
    QVERIFY(space.ok());
    const auto terminal = fixture.state->createTerminal(space.value.id, QStringLiteral("blocked"), fixture.workDir,
                                                        {QStringLiteral("cat")}, 80, 24);
    QVERIFY(terminal.ok());
    QVERIFY(fixture.state->report(terminal.value.id, QStringLiteral("blocked"), QString()).ok());

    bool called = false;
    bool ok = true;
    QString error;
    fixture.agentBackend->prompt(terminal.value.id, QStringLiteral("oi"),
                                 [&](bool success, const QString&, const QString& message) {
                                     called = true;
                                     ok = success;
                                     error = message;
                                 });
    QTRY_VERIFY(called);
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("agente bloqueado"));
}

void TstBelkaBackend::attachCommandConnectsTerminalToServer()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    const auto space = fixture.state->createSpace(QStringLiteral("attach"), fixture.workDir);
    QVERIFY(space.ok());
    const auto terminal = fixture.state->createTerminal(space.value.id, QStringLiteral("cat"), fixture.workDir,
                                                        {QStringLiteral("cat")}, 80, 24);
    QVERIFY(terminal.ok());

    QByteArray output;
    terminal::Pty pty;
    connect(&pty, &terminal::Pty::dataReceived, this, [&output](const QByteArray& data) { output.append(data); });
    pty.setExtraEnvironment({QStringLiteral("BELKA_SOCKET_PATH=%1").arg(fixture.socketPath)});

    QStringList command = backend::BelkaBackend().attachCommand(terminal.value.id);
    QVERIFY(command.size() == 3);
    command[0] = QStringLiteral(BELKA_STRINGIFY(BELKA_SERVER_BINARY));
    QVERIFY(pty.start(command.at(0), command.mid(1), fixture.workDir, QSize(80, 24)));

    QTRY_VERIFY(!output.isEmpty());
    pty.write(QByteArrayLiteral("belka-attach\n"));
    QTRY_VERIFY(output.count("belka-attach") >= 2);
}

void TstBelkaBackend::closeTerminalRemovesFromSnapshot()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);
    QTRY_COMPARE(fixture.agentBackend->snapshot().agents.size(), 1);

    bool closed = false;
    fixture.agentBackend->closeTerminal(paneId, [&closed](bool ok, const QString&, const QString&) { closed = ok; });
    QTRY_VERIFY(closed);
    QTRY_VERIFY(fixture.agentBackend->snapshot().agents.isEmpty());
}

void TstBelkaBackend::closeSpaceRemovesSpaceAndTerminals()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);
    QTRY_COMPARE(fixture.agentBackend->snapshot().agents.size(), 1);

    bool closed = false;
    fixture.agentBackend->closeSpace(spaceId, [&closed](bool ok, const QString&, const QString&) { closed = ok; });
    QTRY_VERIFY(closed);
    QTRY_VERIFY(fixture.agentBackend->snapshot().workspaces.isEmpty());
    QVERIFY(fixture.agentBackend->snapshot().agents.isEmpty());
}

void TstBelkaBackend::setTerminalPermissionsUpdatesSnapshot()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);
    const auto canWrite = [&fixture, &paneId] {
        const herdr::Agent* agent = fixture.agentBackend->snapshot().findAgent(paneId);
        return agent != nullptr && agent->canWriteGeneral;
    };
    QVERIFY(!canWrite());

    bool granted = false;
    fixture.agentBackend->setTerminalPermissions(paneId, true, [&granted](bool ok, const QString&, const QString&) {
        granted = ok;
    });
    QTRY_VERIFY(granted);
    QTRY_VERIFY(canWrite());

    bool revoked = false;
    fixture.agentBackend->setTerminalPermissions(paneId, false, [&revoked](bool ok, const QString&, const QString&) {
        revoked = ok;
    });
    QTRY_VERIFY(revoked);
    QTRY_VERIFY(!canWrite());
}

void TstBelkaBackend::restartTerminalRevivesDeadTerminal()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QString paneId;
    createShellThrough(*fixture.agentBackend, spaceId, paneId);
    QTRY_COMPARE(fixture.agentBackend->snapshot().agents.size(), 1);

    fixture.state->shutdown();
    bool renamed = false;
    fixture.agentBackend->renameTerminal(paneId, QStringLiteral("parado"),
                                         [&renamed](bool ok, const QString&, const QString&) { renamed = ok; });
    QTRY_VERIFY(renamed);
    QTRY_VERIFY(!fixture.agentBackend->snapshot().agents.first().alive);

    bool restarted = false;
    fixture.agentBackend->restartTerminal(paneId, false,
                                          [&restarted](bool ok, const QString&, const QString&) { restarted = ok; });
    QTRY_VERIFY(restarted);
    QTRY_VERIFY(fixture.agentBackend->snapshot().agents.first().alive);
}

void TstBelkaBackend::agentCwdFollowsForegroundDirectory()
{
#if !defined(Q_OS_LINUX) && !defined(Q_OS_MACOS)
    QSKIP("foreground directory lookup is implemented for Linux and macOS only");
#else
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);

    const QStringList command {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                               QStringLiteral("cd /tmp && exec sleep 5")};
    const auto created = fixture.state->createTerminal(spaceId, QStringLiteral("cd"), QString(), command, 80, 24);
    QVERIFY(created.ok());
    const QString tmp = QFileInfo(QStringLiteral("/tmp")).canonicalFilePath();
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(fixture.agentBackend->snapshot().agents.value(0).cwd).canonicalFilePath(), tmp,
                              5000);
#endif
}

void TstBelkaBackend::configureSpaceUpdatesWorkspacePatterns()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QVERIFY(fixture.agentBackend->supportsSpaceConfig());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);

    bool configured = false;
    fixture.agentBackend->configureSpace(spaceId, {QStringLiteral(".worktrees/*/*")},
                                         [&configured](bool ok, const QString&, const QString&) { configured = ok; });
    QTRY_VERIFY(configured);
    QTRY_COMPARE(fixture.agentBackend->snapshot().workspaces.first().worktreePatterns.size(), 1);
    const herdr::Workspace& workspace = fixture.agentBackend->snapshot().workspaces.first();
    QCOMPARE(workspace.worktreePatterns.first(), QStringLiteral(".worktrees/*/*"));
    QCOMPARE(workspace.cwd, fixture.workDir);
}

void TstBelkaBackend::notesRoundTripThroughServer()
{
    Fixture fixture;
    QVERIFY(fixture.started);
    QTRY_VERIFY(fixture.agentBackend->isConnected());
    QString spaceId;
    createSpaceThrough(*fixture.agentBackend, fixture.workDir, spaceId);
    QVERIFY(fixture.agentBackend->supportsNotes());

    int changes = 0;
    QStringList doneTitles;
    connect(fixture.agentBackend.get(), &backend::AgentBackend::noteChanged, this,
            [&changes](const protocol::Note&) { ++changes; });
    connect(fixture.agentBackend.get(), &backend::AgentBackend::noteDone, this,
            [&doneTitles](const QString&, const QString&, const QString& title, const QString&) {
                doneTitles.append(title);
            });

    protocol::Note draft;
    draft.boardId = spaceId;
    draft.title = QStringLiteral("Revisar");
    draft.tags = {QStringLiteral("bug")};
    protocol::Note created;
    bool createdOk = false;
    fixture.agentBackend->createNote(draft, [&](bool ok, const protocol::Note& note, const QString&) {
        createdOk = ok;
        created = note;
    });
    QVERIFY(QTest::qWaitFor([&createdOk] { return createdOk; }, 5000));
    QVERIFY(!created.id.isEmpty());
    QCOMPARE(created.author, QStringLiteral("user"));
    QCOMPARE(created.tags, (QStringList {QStringLiteral("bug")}));

    QList<protocol::Note> listed;
    bool listed_ok = false;
    fixture.agentBackend->listNotes(spaceId, [&](bool ok, const QList<protocol::Note>& notes, const QString&) {
        listed_ok = ok;
        listed = notes;
    });
    QVERIFY(QTest::qWaitFor([&listed_ok] { return listed_ok; }, 5000));
    QCOMPARE(listed.size(), 1);

    bool moved = false;
    fixture.agentBackend->moveNote(created.id, 15, 25, [&](bool ok, const protocol::Note& note, const QString&) {
        moved = ok && note.x == 15 && note.y == 25;
    });
    QVERIFY(QTest::qWaitFor([&moved] { return moved; }, 5000));

    bool updated = false;
    protocol::Note edited = created;
    edited.title = QStringLiteral("Revisar tudo");
    fixture.agentBackend->updateNote(edited, [&](bool ok, const protocol::Note& note, const QString&) {
        updated = ok && note.title == QLatin1String("Revisar tudo");
    });
    QVERIFY(QTest::qWaitFor([&updated] { return updated; }, 5000));

    QString undoToken;
    bool doneOk = false;
    fixture.agentBackend->doneNote(created.id, [&](bool ok, const QString& id, const QString&) {
        doneOk = ok;
        undoToken = id;
    });
    QVERIFY(QTest::qWaitFor([&doneOk] { return doneOk; }, 5000));
    QVERIFY(!undoToken.isEmpty());

    protocol::Note restored;
    bool undone = false;
    fixture.agentBackend->undoNote(undoToken, [&](bool ok, const protocol::Note& note, const QString&) {
        undone = ok;
        restored = note;
    });
    QVERIFY(QTest::qWaitFor([&undone] { return undone; }, 5000));
    QCOMPARE(restored.id, created.id);
    QCOMPARE(restored.title, QStringLiteral("Revisar tudo"));

    QTRY_COMPARE(doneTitles, QStringList {QStringLiteral("Revisar tudo")});
    QTRY_VERIFY(changes >= 3);
}

QTEST_MAIN(TstBelkaBackend)
#include "tst_belkabackend.moc"
