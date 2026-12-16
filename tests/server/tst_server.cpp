#include "protocol/protocol.h"
#include "server/controlserver.h"
#include "server/serverstate.h"

#include <QDir>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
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

}

class TstServer : public QObject {
    Q_OBJECT

private slots:
    void controlProtocolAndSpaceEvents();
    void terminalRunsCommandAndReadsOutput();
    void attachedClientReachesProcess();
    void promptIsRefusedWhenAgentBlocked();
    void stateSurvivesRestartWithTerminalsDead();
};

void TstServer::controlProtocolAndSpaceEvents()
{
    Harness harness;
    QVERIFY(harness.started);
    TestClient client(harness.socketPath);
    QVERIFY(client.connected());

    QCOMPARE(resultOf(client.request(QStringLiteral("server.info"))).value(QStringLiteral("protocol")).toInt(),
             protocol::kVersion);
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

QTEST_GUILESS_MAIN(TstServer)
#include "tst_server.moc"
