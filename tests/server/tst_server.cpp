#include "protocol/protocol.h"
#include "server/controlserver.h"
#include "server/serverstate.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QPoint>
#include <QRect>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace belka;

namespace {

template <typename Predicate>
bool waitUntil(Predicate predicate, int timeoutMs = 5000)
{
    QElapsedTimer timer;
    timer.start();
    while (!predicate()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QTest::qWait(20);
    }
    return true;
}

QJsonObject resultOf(const QJsonObject& response)
{
    return response.value(QStringLiteral("result")).toObject();
}

QString errorCodeOf(const QJsonObject& response)
{
    return response.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString();
}

class TestClient {
public:
    explicit TestClient(const QString& socketPath)
    {
        QObject::connect(&m_socket, &QLocalSocket::readyRead, [this] { onReadyRead(); });
        m_socket.connectToServer(socketPath);
        waitUntil([this] { return connected(); });
    }

    bool connected() const { return m_socket.state() == QLocalSocket::ConnectedState; }

    QJsonObject request(const QString& method, const QJsonObject& params = {})
    {
        const int id = ++m_lastId;
        m_socket.write(protocol::encodeLine({{QStringLiteral("id"), id},
                                             {QStringLiteral("method"), method},
                                             {QStringLiteral("params"), params}}));
        waitUntil([this, id] { return m_responses.contains(id); });
        return m_responses.value(id);
    }

    bool waitForEvent(const QString& name)
    {
        return waitUntil([this, name] { return hasEvent(name); });
    }

    void enterRawMode()
    {
        m_raw = m_buffer;
        m_buffer.clear();
        m_rawMode = true;
    }

    void sendRaw(const QByteArray& data) { m_socket.write(data); }
    QByteArray raw() const { return m_raw; }
    QList<QJsonObject> events() const { return m_events; }

private:
    bool hasEvent(const QString& name) const
    {
        for (const QJsonObject& event : m_events) {
            if (event.value(QStringLiteral("event")).toString() == name) {
                return true;
            }
        }
        return false;
    }

    void onReadyRead()
    {
        if (m_rawMode) {
            m_raw.append(m_socket.readAll());
            return;
        }
        m_buffer.append(m_socket.readAll());
        for (qsizetype newline = m_buffer.indexOf('\n'); newline >= 0; newline = m_buffer.indexOf('\n')) {
            const QJsonObject message = QJsonDocument::fromJson(m_buffer.left(newline)).object();
            m_buffer.remove(0, newline + 1);
            if (message.contains(QStringLiteral("event"))) {
                m_events.append(message);
            } else {
                m_responses.insert(message.value(QStringLiteral("id")).toInt(), message);
            }
        }
    }

    QLocalSocket m_socket;
    QByteArray m_buffer;
    QByteArray m_raw;
    bool m_rawMode = false;
    int m_lastId = 0;
    QHash<int, QJsonObject> m_responses;
    QList<QJsonObject> m_events;
};

class Harness {
public:
    Harness()
        : socketPath(dir.path() + QStringLiteral("/run/belka.sock")),
          dataDir(dir.path() + QStringLiteral("/data")),
          workDir(dir.path() + QStringLiteral("/work"))
    {
        QDir().mkpath(workDir);
        start();
    }

    void start()
    {
        state = std::make_unique<server::ServerState>(dataDir, socketPath);
        server = std::make_unique<server::ControlServer>(state.get());
        QString error;
        started = state->isReady() && server->start(socketPath, &error);
    }

    void stop()
    {
        server.reset();
        state.reset();
    }

    QTemporaryDir dir;
    QString socketPath;
    QString dataDir;
    QString workDir;
    std::unique_ptr<server::ServerState> state;
    std::unique_ptr<server::ControlServer> server;
    bool started = false;
};

QString createSpace(TestClient& client, const Harness& harness)
{
    return resultOf(client.request(QStringLiteral("space.create"),
                                   {{QStringLiteral("name"), QStringLiteral("demo")},
                                    {QStringLiteral("cwd"), harness.workDir}}))
        .value(QStringLiteral("id"))
        .toString();
}

QString createTerminal(TestClient& client, const QString& spaceId, const QStringList& command)
{
    QJsonArray commandArray;
    for (const QString& argument : command) {
        commandArray.append(argument);
    }
    return resultOf(client.request(QStringLiteral("terminal.create"),
                                   {{QStringLiteral("spaceId"), spaceId},
                                    {QStringLiteral("command"), commandArray},
                                    {QStringLiteral("cols"), 80},
                                    {QStringLiteral("rows"), 24}}))
        .value(QStringLiteral("id"))
        .toString();
}

QString readText(TestClient& client, const QString& terminalId)
{
    return resultOf(client.request(QStringLiteral("terminal.read"), {{QStringLiteral("terminalId"), terminalId}}))
        .value(QStringLiteral("text"))
        .toString();
}

QString readTokenFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

struct Spawned {
    QString terminalId;
    QString token;
};

Spawned spawnAgentTerminal(TestClient& client, const Harness& harness, const QString& spaceId, const QString& tag)
{
    const QString tokenFile = harness.workDir + QStringLiteral("/token-") + tag;
    const QString terminalId = createTerminal(client, spaceId,
                                              {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                               QStringLiteral("printf %s \"$BELKA_TERMINAL_TOKEN\" > \"$0\"; sleep 5"),
                                               tokenFile});
    QString token;
    waitUntil([&] {
        token = readTokenFile(tokenFile);
        return token.size() == 64;
    });
    return {terminalId, token};
}

QJsonObject identify(TestClient& client, const QString& token)
{
    return client.request(QStringLiteral("session.identify"), {{QStringLiteral("token"), token}});
}

QJsonObject createNoteOn(TestClient& client, const QString& boardId, const QString& title)
{
    return resultOf(client.request(QStringLiteral("note.create"),
                                   {{QStringLiteral("boardId"), boardId}, {QStringLiteral("title"), title}}));
}

QJsonObject createNoteAt(TestClient& client, const QString& boardId, const QString& title, int x, int y)
{
    return resultOf(client.request(QStringLiteral("note.create"),
                                   {{QStringLiteral("boardId"), boardId},
                                    {QStringLiteral("title"), title},
                                    {QStringLiteral("x"), x},
                                    {QStringLiteral("y"), y}}));
}

QRect rectOf(const QJsonObject& note)
{
    return QRect(note.value(QStringLiteral("x")).toInt(), note.value(QStringLiteral("y")).toInt(),
                 protocol::kNoteWidth, protocol::kNoteHeight);
}

bool sawEvent(const TestClient& client, const QString& name, const QString& key, const QString& id)
{
    for (const QJsonObject& event : client.events()) {
        if (event.value(QStringLiteral("event")).toString() == name
            && event.value(QStringLiteral("data")).toObject().value(key).toString() == id) {
            return true;
        }
    }
    return false;
}

}

class TstServer : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void controlProtocolAndSpaceEvents();
    void terminalRunsCommandAndReadsOutput();
    void commandRunsInsideShellThatSurvivesIt();
    void commandArgumentsReachProgramIntact();
    void restartTypesCommandInNewShell();
    void agentIsRecognizedAsChildOfShell();
    void attachedClientReachesProcess();
    void promptIsRefusedWhenAgentBlocked();
    void stateSurvivesRestartWithTerminalsDead();
    void identifyRequiresValidToken();
    void identifiedClientSeesOnlyItsSpace();
    void identifiedClientIsRefusedOutsideItsSpace();
    void identifiedClientReceivesOnlyItsEvents();
    void spaceConfigureStoresPatternsAndRefusesAgents();
    void noteCreateListUpdateMove();
    void noteRejectsBadInput();
    void noteDoneThenUndoRestoresSameId();
    void noteUndoExpires();
    void notesSurviveRestart();
    void closeSpaceDeletesItsNotes();
    void identifiedAgentWritesOnlyItsBoardAndGeneralWhenAllowed();
    void identifiedAgentReceivesOnlyItsBoardNoteEvents();
    void noteWithoutPositionTakesFreeSlot();
    void noteWithoutPositionSkipsOccupiedSlot();
    void explicitNotePositionIsKept();
    void noteWithoutPositionIgnoresOtherBoards();
};

void TstServer::initTestCase()
{
    qputenv("SHELL", "/bin/sh");
    qputenv("ENV", "");
    qputenv("PS1", "$ ");
}

void TstServer::controlProtocolAndSpaceEvents()
{
    Harness harness;
    QVERIFY(harness.started);
    TestClient client(harness.socketPath);
    QVERIFY(client.connected());

    const QJsonObject info = resultOf(client.request(QStringLiteral("server.info")));
    QCOMPARE(info.value(QStringLiteral("protocol")).toInt(), protocol::kVersion);
    QCOMPARE(info.value(QStringLiteral("executable")).toString(), QCoreApplication::applicationFilePath());
    QVERIFY(QDateTime::fromString(info.value(QStringLiteral("startedAt")).toString(), Qt::ISODateWithMs).isValid());
    QVERIFY(client.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));

    const QString spaceId = createSpace(client, harness);
    QVERIFY(!spaceId.isEmpty());
    QVERIFY(client.waitForEvent(QStringLiteral("space.created")));

    const QJsonObject snapshot = resultOf(client.request(QStringLiteral("state.snapshot")));
    QCOMPARE(snapshot.value(QStringLiteral("spaces")).toArray().size(), 1);
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("space.create"),
                                        {{QStringLiteral("name"), QStringLiteral("")},
                                         {QStringLiteral("cwd"), harness.workDir}})),
             QStringLiteral("bad_request"));
}

void TstServer::terminalRunsCommandAndReadsOutput()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString spaceId = createSpace(client, harness);
    const QString terminalId = createTerminal(client, spaceId,
                                              {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                               QStringLiteral("echo oi; sleep 5")});
    QVERIFY(!terminalId.isEmpty());
    QVERIFY(waitUntil([&] { return readText(client, terminalId).contains(QStringLiteral("oi")); }));
}

void TstServer::commandRunsInsideShellThatSurvivesIt()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString spaceId = createSpace(client, harness);
    const QString terminalId = createTerminal(client, spaceId,
                                              {QStringLiteral("sh"), QStringLiteral("-c"),
                                               QStringLiteral("echo oi; exit")});
    QVERIFY(!terminalId.isEmpty());
    QVERIFY(waitUntil([&] { return readText(client, terminalId).contains(QStringLiteral("\noi")); }));
    QTest::qWait(300);

    TestClient attached(harness.socketPath);
    QVERIFY(attached.request(QStringLiteral("terminal.attach"), {{QStringLiteral("terminalId"), terminalId}})
                .contains(QStringLiteral("result")));
    attached.enterRawMode();
    attached.sendRaw("echo de''pois\r");
    QVERIFY(waitUntil([&] { return readText(client, terminalId).contains(QStringLiteral("depois")); }));
    const QJsonObject terminal = resultOf(client.request(QStringLiteral("state.snapshot")))
                                     .value(QStringLiteral("terminals"))
                                     .toArray()
                                     .first()
                                     .toObject();
    QVERIFY(terminal.value(QStringLiteral("alive")).toBool());
}

void TstServer::commandArgumentsReachProgramIntact()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString spaceId = createSpace(client, harness);
    const QString outFile = harness.workDir + QStringLiteral("/args out");
    const QString terminalId = createTerminal(client, spaceId,
                                              {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                               QStringLiteral("printf '%s|' \"$1\" \"$2\" > \"$0\""), outFile,
                                               QStringLiteral("two words"), QStringLiteral("it's $HOME")});
    QVERIFY(!terminalId.isEmpty());
    QString written;
    QVERIFY(waitUntil([&] {
        written = readTokenFile(outFile);
        return !written.isEmpty();
    }));
    QCOMPARE(written, QStringLiteral("two words|it's $HOME|"));
}

void TstServer::restartTypesCommandInNewShell()
{
    Harness harness;
    QString terminalId;
    const QString marker = harness.workDir + QStringLiteral("/runs");
    {
        TestClient client(harness.socketPath);
        const QString spaceId = createSpace(client, harness);
        terminalId = createTerminal(client, spaceId,
                                    {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                     QStringLiteral("echo run >> \"$0\""), marker});
        QVERIFY(waitUntil([&] { return readTokenFile(marker) == QStringLiteral("run\n"); }));
    }
    harness.stop();
    harness.start();
    QVERIFY(harness.started);

    TestClient client(harness.socketPath);
    const QJsonObject restarted = resultOf(client.request(QStringLiteral("terminal.restart"),
                                                          {{QStringLiteral("terminalId"), terminalId},
                                                           {QStringLiteral("cols"), 80},
                                                           {QStringLiteral("rows"), 24}}));
    QVERIFY(restarted.value(QStringLiteral("alive")).toBool());
    QVERIFY(waitUntil([&] { return readTokenFile(marker) == QStringLiteral("run\nrun\n"); }));
}

void TstServer::agentIsRecognizedAsChildOfShell()
{
#if !defined(Q_OS_LINUX)
    QSKIP("process name lookup through /proc is Linux only");
#else
    Harness harness;
    const QString fakeAgent = harness.workDir + QStringLiteral("/claude");
    {
        QFile script(fakeAgent);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\nsleep 5\n");
    }
    QVERIFY(QFile::setPermissions(fakeAgent, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));

    TestClient client(harness.socketPath);
    const QString spaceId = createSpace(client, harness);
    const QString terminalId = createTerminal(client, spaceId, {fakeAgent});
    QVERIFY(!terminalId.isEmpty());
    QVERIFY(waitUntil([&] {
        const QJsonObject terminal = resultOf(client.request(QStringLiteral("state.snapshot")))
                                         .value(QStringLiteral("terminals"))
                                         .toArray()
                                         .first()
                                         .toObject();
        return terminal.value(QStringLiteral("agent")).toString() == QStringLiteral("claude");
    }));
#endif
}

void TstServer::attachedClientReachesProcess()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceId = createSpace(control, harness);
    const QString terminalId = createTerminal(control, spaceId, {QStringLiteral("/bin/cat")});
    QVERIFY(!terminalId.isEmpty());

    TestClient terminal(harness.socketPath);
    const QJsonObject attached = terminal.request(QStringLiteral("terminal.attach"),
                                                  {{QStringLiteral("terminalId"), terminalId}});
    QVERIFY(attached.contains(QStringLiteral("result")));
    QCOMPARE(resultOf(attached).value(QStringLiteral("terminal")).toObject().value(QStringLiteral("id")).toString(),
             terminalId);

    terminal.enterRawMode();
    terminal.sendRaw("ping\n");
    QVERIFY(waitUntil([&] { return terminal.raw().contains("ping"); }));
}

void TstServer::promptIsRefusedWhenAgentBlocked()
{
    Harness harness;
    TestClient client(harness.socketPath);
    QVERIFY(client.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));
    const QString spaceId = createSpace(client, harness);
    const QString terminalId = createTerminal(client, spaceId,
                                              {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                               QStringLiteral("sleep 5")});
    QVERIFY(!terminalId.isEmpty());

    QCOMPARE(errorCodeOf(client.request(QStringLiteral("agent.prompt"),
                                        {{QStringLiteral("terminalId"), terminalId},
                                         {QStringLiteral("text"), QStringLiteral("oi")}})),
             QStringLiteral("bad_request"));

    QVERIFY(client.request(QStringLiteral("agent.report"),
                           {{QStringLiteral("terminalId"), terminalId},
                            {QStringLiteral("status"), QStringLiteral("blocked")}})
                .contains(QStringLiteral("result")));
    QVERIFY(client.waitForEvent(QStringLiteral("terminal.status_changed")));

    const QJsonObject terminal = resultOf(client.request(QStringLiteral("state.snapshot")))
                                     .value(QStringLiteral("terminals"))
                                     .toArray()
                                     .first()
                                     .toObject();
    QCOMPARE(terminal.value(QStringLiteral("status")).toString(), QStringLiteral("blocked"));
    QCOMPARE(terminal.value(QStringLiteral("agent")).toString(), QStringLiteral("claude"));

    QCOMPARE(errorCodeOf(client.request(QStringLiteral("agent.prompt"),
                                        {{QStringLiteral("terminalId"), terminalId},
                                         {QStringLiteral("text"), QStringLiteral("1")}})),
             QStringLiteral("agent_blocked"));
}

void TstServer::stateSurvivesRestartWithTerminalsDead()
{
    Harness harness;
    QString terminalId;
    {
        TestClient client(harness.socketPath);
        const QString spaceId = createSpace(client, harness);
        terminalId = createTerminal(client, spaceId, {QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                                      QStringLiteral("sleep 5")});
        QVERIFY(!terminalId.isEmpty());
    }
    harness.stop();
    harness.start();
    QVERIFY(harness.started);

    TestClient client(harness.socketPath);
    const QJsonArray terminals = resultOf(client.request(QStringLiteral("state.snapshot")))
                                     .value(QStringLiteral("terminals"))
                                     .toArray();
    QCOMPARE(terminals.size(), 1);
    const QJsonObject dead = terminals.first().toObject();
    QCOMPARE(dead.value(QStringLiteral("id")).toString(), terminalId);
    QVERIFY(!dead.value(QStringLiteral("alive")).toBool());

    QCOMPARE(createSpace(client, harness), QStringLiteral("s2"));

    const QJsonObject restarted = resultOf(client.request(QStringLiteral("terminal.restart"),
                                                          {{QStringLiteral("terminalId"), terminalId},
                                                           {QStringLiteral("cols"), 80},
                                                           {QStringLiteral("rows"), 24}}));
    QCOMPARE(restarted.value(QStringLiteral("id")).toString(), terminalId);
    QVERIFY(restarted.value(QStringLiteral("alive")).toBool());
}

void TstServer::spaceConfigureStoresPatternsAndRefusesAgents()
{
    Harness harness;
    QString spaceId;
    {
        TestClient client(harness.socketPath);
        QVERIFY(client.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));
        spaceId = createSpace(client, harness);
        const QJsonObject configured = resultOf(client.request(
            QStringLiteral("space.configure"),
            {{QStringLiteral("spaceId"), spaceId},
             {QStringLiteral("worktreePatterns"), QJsonArray {QStringLiteral(".worktrees/*/*"), QStringLiteral("  "),
                                                              QStringLiteral("../demo-wt/*")}}}));
        QCOMPARE(configured.value(QStringLiteral("worktreePatterns")).toArray().size(), 2);
        QVERIFY(client.waitForEvent(QStringLiteral("space.updated")));
        QCOMPARE(errorCodeOf(client.request(QStringLiteral("space.configure"),
                                            {{QStringLiteral("spaceId"), QStringLiteral("s404")},
                                             {QStringLiteral("worktreePatterns"), QJsonArray()}})),
                 QStringLiteral("not_found"));
    }

    TestClient control(harness.socketPath);
    const Spawned agent = spawnAgentTerminal(control, harness, spaceId, QStringLiteral("cfg"));
    QVERIFY(!agent.token.isEmpty());
    TestClient rogue(harness.socketPath);
    QVERIFY(resultOf(identify(rogue, agent.token)).contains(QStringLiteral("spaceId")));
    QCOMPARE(errorCodeOf(rogue.request(QStringLiteral("space.configure"),
                                       {{QStringLiteral("spaceId"), spaceId},
                                        {QStringLiteral("worktreePatterns"), QJsonArray()}})),
             QStringLiteral("forbidden"));

    harness.stop();
    harness.start();
    QVERIFY(harness.started);
    TestClient reader(harness.socketPath);
    const QJsonArray patterns = resultOf(reader.request(QStringLiteral("state.snapshot")))
                                    .value(QStringLiteral("spaces"))
                                    .toArray()
                                    .first()
                                    .toObject()
                                    .value(QStringLiteral("worktreePatterns"))
                                    .toArray();
    QCOMPARE(patterns.size(), 2);
    QCOMPARE(patterns.first().toString(), QStringLiteral(".worktrees/*/*"));
}

void TstServer::identifyRequiresValidToken()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceId = createSpace(control, harness);
    const Spawned agent = spawnAgentTerminal(control, harness, spaceId, QStringLiteral("a"));
    QVERIFY(!agent.token.isEmpty());

    TestClient rogue(harness.socketPath);
    QCOMPARE(errorCodeOf(identify(rogue, QStringLiteral("0123"))), QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(identify(rogue, QString())), QStringLiteral("forbidden"));

    const QJsonObject identified = identify(rogue, agent.token);
    QCOMPARE(resultOf(identified).value(QStringLiteral("terminalId")).toString(), agent.terminalId);
    QCOMPARE(resultOf(identified).value(QStringLiteral("spaceId")).toString(), spaceId);
    QCOMPARE(errorCodeOf(identify(rogue, agent.token)), QStringLiteral("forbidden"));
}

void TstServer::identifiedClientSeesOnlyItsSpace()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceA = createSpace(control, harness);
    const QString spaceB = createSpace(control, harness);
    const Spawned a = spawnAgentTerminal(control, harness, spaceA, QStringLiteral("a"));
    const Spawned b = spawnAgentTerminal(control, harness, spaceB, QStringLiteral("b"));
    QCOMPARE(resultOf(control.request(QStringLiteral("state.snapshot"))).value(QStringLiteral("spaces")).toArray().size(),
             2);

    TestClient agent(harness.socketPath);
    QVERIFY(identify(agent, a.token).contains(QStringLiteral("result")));
    const QJsonObject snapshot = resultOf(agent.request(QStringLiteral("state.snapshot")));
    const QJsonArray spaces = snapshot.value(QStringLiteral("spaces")).toArray();
    QCOMPARE(spaces.size(), 1);
    QCOMPARE(spaces.first().toObject().value(QStringLiteral("id")).toString(), spaceA);
    const QJsonArray terminals = snapshot.value(QStringLiteral("terminals")).toArray();
    QCOMPARE(terminals.size(), 1);
    QCOMPARE(terminals.first().toObject().value(QStringLiteral("id")).toString(), a.terminalId);
    QVERIFY(b.token != a.token);
}

void TstServer::identifiedClientIsRefusedOutsideItsSpace()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceA = createSpace(control, harness);
    const QString spaceB = createSpace(control, harness);
    const Spawned a = spawnAgentTerminal(control, harness, spaceA, QStringLiteral("a"));
    const Spawned b = spawnAgentTerminal(control, harness, spaceB, QStringLiteral("b"));
    const QString otherA = createTerminal(control, spaceA,
                                          {QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("sleep 5")});

    TestClient agent(harness.socketPath);
    QVERIFY(identify(agent, a.token).contains(QStringLiteral("result")));

    const QString forbidden = QStringLiteral("forbidden");
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("agent.prompt"),
                                       {{QStringLiteral("terminalId"), b.terminalId},
                                        {QStringLiteral("text"), QStringLiteral("oi")}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.read"),
                                       {{QStringLiteral("terminalId"), b.terminalId}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.attach"),
                                       {{QStringLiteral("terminalId"), b.terminalId}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.rename"),
                                       {{QStringLiteral("terminalId"), b.terminalId},
                                        {QStringLiteral("name"), QStringLiteral("x")}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.resize"),
                                       {{QStringLiteral("terminalId"), b.terminalId},
                                        {QStringLiteral("cols"), 80},
                                        {QStringLiteral("rows"), 24}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("space.create"),
                                       {{QStringLiteral("name"), QStringLiteral("x")},
                                        {QStringLiteral("cwd"), harness.workDir}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.create"),
                                       {{QStringLiteral("spaceId"), spaceA},
                                        {QStringLiteral("command"), QJsonArray {QStringLiteral("/bin/sh")}},
                                        {QStringLiteral("cols"), 80},
                                        {QStringLiteral("rows"), 24}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.close"),
                                       {{QStringLiteral("terminalId"), otherA}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("agent.report"),
                                       {{QStringLiteral("terminalId"), otherA},
                                        {QStringLiteral("status"), QStringLiteral("blocked")}})),
             forbidden);
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("server.shutdown"))), forbidden);
    QCOMPARE(errorCodeOf(identify(agent, b.token)), forbidden);

    QVERIFY(agent.request(QStringLiteral("terminal.read"), {{QStringLiteral("terminalId"), a.terminalId}})
                .contains(QStringLiteral("result")));
    QVERIFY(agent.request(QStringLiteral("agent.report"),
                          {{QStringLiteral("terminalId"), a.terminalId}, {QStringLiteral("status"), QStringLiteral("idle")}})
                .contains(QStringLiteral("result")));
}

void TstServer::identifiedClientReceivesOnlyItsEvents()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceA = createSpace(control, harness);
    const QString spaceB = createSpace(control, harness);
    const Spawned a = spawnAgentTerminal(control, harness, spaceA, QStringLiteral("a"));

    TestClient agent(harness.socketPath);
    QVERIFY(identify(agent, a.token).contains(QStringLiteral("result")));
    QVERIFY(agent.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));

    const QString sleepCommand = QStringLiteral("sleep 5");
    const QString bTerminal = createTerminal(control, spaceB,
                                             {QStringLiteral("/bin/sh"), QStringLiteral("-c"), sleepCommand});
    const QString aTerminal = createTerminal(control, spaceA,
                                             {QStringLiteral("/bin/sh"), QStringLiteral("-c"), sleepCommand});
    QVERIFY(waitUntil([&] { return sawEvent(agent, QStringLiteral("terminal.created"), QStringLiteral("id"), aTerminal); }));
    QVERIFY(!sawEvent(agent, QStringLiteral("terminal.created"), QStringLiteral("id"), bTerminal));

    QVERIFY(control.request(QStringLiteral("terminal.close"), {{QStringLiteral("terminalId"), bTerminal}})
                .contains(QStringLiteral("result")));
    QVERIFY(control.request(QStringLiteral("terminal.close"), {{QStringLiteral("terminalId"), aTerminal}})
                .contains(QStringLiteral("result")));
    QVERIFY(waitUntil([&] {
        return sawEvent(agent, QStringLiteral("terminal.closed"), QStringLiteral("terminalId"), aTerminal);
    }));
    QVERIFY(!sawEvent(agent, QStringLiteral("terminal.closed"), QStringLiteral("terminalId"), bTerminal));
}

void TstServer::noteCreateListUpdateMove()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);

    const QJsonObject created = createNoteOn(client, space, QStringLiteral("Revisar PR"));
    QCOMPARE(created.value(QStringLiteral("id")).toString(), QStringLiteral("n1"));
    QCOMPARE(created.value(QStringLiteral("boardId")).toString(), space);
    QCOMPARE(created.value(QStringLiteral("author")).toString(), QStringLiteral("user"));
    QCOMPARE(created.value(QStringLiteral("color")).toString(), QStringLiteral("yellow"));
    QVERIFY(created.value(QStringLiteral("createdAt")).toString().endsWith(QLatin1Char('Z')));

    const QJsonArray listed = resultOf(client.request(QStringLiteral("note.list"),
                                                      {{QStringLiteral("boardId"), space}}))
                                  .value(QStringLiteral("notes"))
                                  .toArray();
    QCOMPARE(listed.size(), 1);

    const QJsonObject updated = resultOf(client.request(
        QStringLiteral("note.update"),
        {{QStringLiteral("noteId"), QStringLiteral("n1")},
         {QStringLiteral("title"), QStringLiteral("Revisar PR 2")},
         {QStringLiteral("tags"), QJsonArray {QStringLiteral("feature")}}}));
    QCOMPARE(updated.value(QStringLiteral("title")).toString(), QStringLiteral("Revisar PR 2"));
    QCOMPARE(updated.value(QStringLiteral("tags")).toArray().size(), 1);

    const QJsonObject moved = resultOf(client.request(QStringLiteral("note.move"),
                                                      {{QStringLiteral("noteId"), QStringLiteral("n1")},
                                                       {QStringLiteral("x"), 40},
                                                       {QStringLiteral("y"), 12}}));
    QCOMPARE(moved.value(QStringLiteral("x")).toInt(), 40);
    QCOMPARE(moved.value(QStringLiteral("y")).toInt(), 12);
    QCOMPARE(moved.value(QStringLiteral("title")).toString(), QStringLiteral("Revisar PR 2"));
}

void TstServer::noteRejectsBadInput()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);

    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.create"),
                                        {{QStringLiteral("boardId"), space}, {QStringLiteral("title"), QStringLiteral("  ")}})),
             QStringLiteral("bad_request"));
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.create"),
                                        {{QStringLiteral("boardId"), space},
                                         {QStringLiteral("title"), QStringLiteral("x")},
                                         {QStringLiteral("color"), QStringLiteral("roxo")}})),
             QStringLiteral("bad_request"));
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.create"),
                                        {{QStringLiteral("boardId"), QStringLiteral("s999")},
                                         {QStringLiteral("title"), QStringLiteral("x")}})),
             QStringLiteral("not_found"));
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.move"),
                                        {{QStringLiteral("noteId"), QStringLiteral("n404")},
                                         {QStringLiteral("x"), 1},
                                         {QStringLiteral("y"), 1}})),
             QStringLiteral("not_found"));
}

void TstServer::noteDoneThenUndoRestoresSameId()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);
    QVERIFY(client.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));
    createNoteOn(client, space, QStringLiteral("apagar"));

    const QJsonObject done = resultOf(client.request(QStringLiteral("note.done"),
                                                     {{QStringLiteral("noteId"), QStringLiteral("n1")}}));
    const QString token = done.value(QStringLiteral("undoToken")).toString();
    QVERIFY(!token.isEmpty());
    QCOMPARE(resultOf(client.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), space}}))
                 .value(QStringLiteral("notes"))
                 .toArray()
                 .size(),
             0);
    QVERIFY(waitUntil([&] { return sawEvent(client, QStringLiteral("note.done"), QStringLiteral("noteId"), QStringLiteral("n1")); }));

    const QJsonObject back = resultOf(client.request(QStringLiteral("note.undo"),
                                                     {{QStringLiteral("undoToken"), token}}));
    QCOMPARE(back.value(QStringLiteral("id")).toString(), QStringLiteral("n1"));
    QCOMPARE(back.value(QStringLiteral("title")).toString(), QStringLiteral("apagar"));
    QCOMPARE(resultOf(client.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), space}}))
                 .value(QStringLiteral("notes"))
                 .toArray()
                 .size(),
             1);
}

void TstServer::noteUndoExpires()
{
    Harness harness;
    harness.state->setUndoWindowMs(200);
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);
    createNoteOn(client, space, QStringLiteral("vencido"));

    const QString token = resultOf(client.request(QStringLiteral("note.done"),
                                                  {{QStringLiteral("noteId"), QStringLiteral("n1")}}))
                              .value(QStringLiteral("undoToken"))
                              .toString();
    QTest::qWait(400);
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.undo"), {{QStringLiteral("undoToken"), token}})),
             QStringLiteral("not_found"));
}

void TstServer::notesSurviveRestart()
{
    Harness harness;
    QString space;
    {
        TestClient client(harness.socketPath);
        space = createSpace(client, harness);
        createNoteOn(client, space, QStringLiteral("guardado"));
    }
    harness.stop();
    harness.start();
    QVERIFY(harness.started);

    TestClient client(harness.socketPath);
    const QJsonArray notes = resultOf(client.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), space}}))
                                 .value(QStringLiteral("notes"))
                                 .toArray();
    QCOMPARE(notes.size(), 1);
    QCOMPARE(notes.first().toObject().value(QStringLiteral("title")).toString(), QStringLiteral("guardado"));
    QCOMPARE(createNoteOn(client, space, QStringLiteral("depois")).value(QStringLiteral("id")).toString(),
             QStringLiteral("n2"));
}

void TstServer::closeSpaceDeletesItsNotes()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString spaceA = createSpace(client, harness);
    const QString spaceB = createSpace(client, harness);
    createNoteOn(client, spaceA, QStringLiteral("do A"));
    createNoteOn(client, spaceA, QStringLiteral("apagar"));
    const QString noteB = createNoteOn(client, spaceB, QStringLiteral("do B")).value(QStringLiteral("id")).toString();
    const QString token = resultOf(client.request(QStringLiteral("note.done"),
                                                  {{QStringLiteral("noteId"), QStringLiteral("n2")}}))
                              .value(QStringLiteral("undoToken"))
                              .toString();
    QVERIFY(!token.isEmpty());

    QVERIFY(client.request(QStringLiteral("space.close"), {{QStringLiteral("spaceId"), spaceA}})
                .contains(QStringLiteral("result")));

    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), spaceA}})),
             QStringLiteral("not_found"));
    QCOMPARE(errorCodeOf(client.request(QStringLiteral("note.undo"), {{QStringLiteral("undoToken"), token}})),
             QStringLiteral("not_found"));
    const QJsonArray kept = resultOf(client.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), spaceB}}))
                                .value(QStringLiteral("notes"))
                                .toArray();
    QCOMPARE(kept.size(), 1);
    QCOMPARE(kept.first().toObject().value(QStringLiteral("id")).toString(), noteB);
}

void TstServer::identifiedAgentWritesOnlyItsBoardAndGeneralWhenAllowed()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceA = createSpace(control, harness);
    const QString spaceB = createSpace(control, harness);
    const Spawned a = spawnAgentTerminal(control, harness, spaceA, QStringLiteral("a"));
    const QString foreignNote = createNoteOn(control, spaceB, QStringLiteral("de outro space"))
                                    .value(QStringLiteral("id"))
                                    .toString();

    TestClient agent(harness.socketPath);
    QVERIFY(identify(agent, a.token).contains(QStringLiteral("result")));

    const QJsonObject own = createNoteOn(agent, spaceA, QStringLiteral("do agente"));
    QCOMPARE(own.value(QStringLiteral("author")).toString(), a.terminalId);
    const QString ownNote = own.value(QStringLiteral("id")).toString();

    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.create"),
                                       {{QStringLiteral("boardId"), spaceB}, {QStringLiteral("title"), QStringLiteral("invasao")}})),
             QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), spaceB}})),
             QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.update"),
                                       {{QStringLiteral("noteId"), foreignNote}, {QStringLiteral("title"), QStringLiteral("x")}})),
             QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.done"), {{QStringLiteral("noteId"), foreignNote}})),
             QStringLiteral("forbidden"));

    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.create"),
                                       {{QStringLiteral("boardId"), QStringLiteral("general")},
                                        {QStringLiteral("title"), QStringLiteral("geral")}})),
             QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.list"), {{QStringLiteral("boardId"), QStringLiteral("general")}})),
             QStringLiteral("forbidden"));
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("terminal.setPermissions"),
                                       {{QStringLiteral("terminalId"), a.terminalId},
                                        {QStringLiteral("canWriteGeneral"), true}})),
             QStringLiteral("forbidden"));

    QVERIFY(control.request(QStringLiteral("terminal.setPermissions"),
                            {{QStringLiteral("terminalId"), a.terminalId}, {QStringLiteral("canWriteGeneral"), true}})
                .contains(QStringLiteral("result")));
    QVERIFY(!createNoteOn(agent, QStringLiteral("general"), QStringLiteral("geral")).value(QStringLiteral("id")).toString().isEmpty());
    QCOMPARE(errorCodeOf(agent.request(QStringLiteral("note.update"),
                                       {{QStringLiteral("noteId"), foreignNote}, {QStringLiteral("title"), QStringLiteral("x")}})),
             QStringLiteral("forbidden"));

    QVERIFY(!ownNote.isEmpty());
}

void TstServer::identifiedAgentReceivesOnlyItsBoardNoteEvents()
{
    Harness harness;
    TestClient control(harness.socketPath);
    const QString spaceA = createSpace(control, harness);
    const QString spaceB = createSpace(control, harness);
    const Spawned a = spawnAgentTerminal(control, harness, spaceA, QStringLiteral("a"));

    TestClient agent(harness.socketPath);
    QVERIFY(identify(agent, a.token).contains(QStringLiteral("result")));
    QVERIFY(agent.request(QStringLiteral("events.subscribe")).contains(QStringLiteral("result")));

    const QString noteB = createNoteOn(control, spaceB, QStringLiteral("so do B")).value(QStringLiteral("id")).toString();
    const QString noteA = createNoteOn(control, spaceA, QStringLiteral("do A")).value(QStringLiteral("id")).toString();
    QVERIFY(waitUntil([&] { return sawEvent(agent, QStringLiteral("note.created"), QStringLiteral("id"), noteA); }));
    QVERIFY(!sawEvent(agent, QStringLiteral("note.created"), QStringLiteral("id"), noteB));

    QVERIFY(control.request(QStringLiteral("note.done"), {{QStringLiteral("noteId"), noteB}}).contains(QStringLiteral("result")));
    QVERIFY(control.request(QStringLiteral("note.done"), {{QStringLiteral("noteId"), noteA}}).contains(QStringLiteral("result")));
    QVERIFY(waitUntil([&] { return sawEvent(agent, QStringLiteral("note.done"), QStringLiteral("noteId"), noteA); }));
    QVERIFY(!sawEvent(agent, QStringLiteral("note.done"), QStringLiteral("noteId"), noteB));
}

void TstServer::noteWithoutPositionTakesFreeSlot()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);

    const QJsonObject first = createNoteOn(client, space, QStringLiteral("um"));
    const QJsonObject second = createNoteOn(client, space, QStringLiteral("dois"));
    const QJsonObject third = createNoteOn(client, space, QStringLiteral("tres"));
    QCOMPARE(rectOf(first).topLeft(), QPoint(24, 24));
    QVERIFY(!rectOf(first).intersects(rectOf(second)));
    QVERIFY(!rectOf(first).intersects(rectOf(third)));
    QVERIFY(!rectOf(second).intersects(rectOf(third)));
}

void TstServer::noteWithoutPositionSkipsOccupiedSlot()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);

    createNoteAt(client, space, QStringLiteral("ocupa"), 24, 24);
    const QJsonObject next = createNoteOn(client, space, QStringLiteral("livre"));
    QCOMPARE(rectOf(next).topLeft(), QPoint(264, 24));
}

void TstServer::explicitNotePositionIsKept()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString space = createSpace(client, harness);

    const QJsonObject origin = createNoteAt(client, space, QStringLiteral("origem"), 0, 0);
    QCOMPARE(origin.value(QStringLiteral("x")).toInt(), 0);
    QCOMPARE(origin.value(QStringLiteral("y")).toInt(), 0);
}

void TstServer::noteWithoutPositionIgnoresOtherBoards()
{
    Harness harness;
    TestClient client(harness.socketPath);
    const QString spaceA = createSpace(client, harness);
    const QString spaceB = createSpace(client, harness);

    createNoteAt(client, spaceB, QStringLiteral("de outro quadro"), 24, 24);
    const QJsonObject here = createNoteOn(client, spaceA, QStringLiteral("aqui"));
    QCOMPARE(rectOf(here).topLeft(), QPoint(24, 24));
}

QTEST_GUILESS_MAIN(TstServer)
#include "tst_server.moc"
