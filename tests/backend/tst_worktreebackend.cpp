#include "backend/belkabackend.h"
#include "protocol/protocol.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace belka;

namespace {

QJsonObject worktreeObject(const QString& terminalId, const QString& path, const QString& base)
{
    protocol::AgentWorktree worktree;
    worktree.terminalId = terminalId;
    worktree.spaceId = QStringLiteral("s1");
    worktree.path = path;
    worktree.base = base;
    worktree.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    return protocol::toJson(worktree);
}

QJsonObject errorReply(qint64 id, const QString& code, const QString& message)
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("error"), QJsonObject {{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}};
}

class FakeWorktreeServer {
public:
    explicit FakeWorktreeServer(const QString& path)
    {
        QLocalServer::removeServer(path);
        m_server.listen(path);
        QObject::connect(&m_server, &QLocalServer::newConnection, &m_server, [this] {
            m_socket = m_server.nextPendingConnection();
            if (!m_socket) {
                return;
            }
            m_socket->setParent(&m_server);
            QObject::connect(m_socket, &QLocalSocket::readyRead, m_socket, [this] { answer(); });
        });
    }

    QList<QJsonObject> requests;

    bool hasClient() const
    {
        return m_socket != nullptr;
    }

    void emitEvent(const QString& name, const QJsonObject& data)
    {
        m_socket->write(protocol::encodeLine({{QStringLiteral("event"), name}, {QStringLiteral("data"), data}}));
        m_socket->flush();
    }

    QJsonObject lastRequest(const QString& method) const
    {
        for (auto it = requests.crbegin(); it != requests.crend(); ++it) {
            if (it->value(QStringLiteral("method")).toString() == method) {
                return *it;
            }
        }
        return {};
    }

private:
    QLocalServer m_server;
    QLocalSocket* m_socket = nullptr;
    QByteArray m_buffer;

    void answer()
    {
        m_buffer.append(m_socket->readAll());
        for (qsizetype newline = m_buffer.indexOf('\n'); newline >= 0; newline = m_buffer.indexOf('\n')) {
            const QJsonObject request = QJsonDocument::fromJson(m_buffer.left(newline)).object();
            m_buffer.remove(0, newline + 1);
            requests.append(request);
            m_socket->write(protocol::encodeLine(reply(request)));
        }
    }

    static QJsonObject reply(const QJsonObject& request)
    {
        const qint64 id = request.value(QStringLiteral("id")).toInteger();
        const QString method = request.value(QStringLiteral("method")).toString();
        const QJsonObject params = request.value(QStringLiteral("params")).toObject();
        const QString path = params.value(QStringLiteral("path")).toString();

        if (method == QLatin1String("server.info")) {
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("startedAt"),
                                                             QDateTime::currentDateTimeUtc().addSecs(3600).toString(Qt::ISODateWithMs)},
                                                            {QStringLiteral("executable"), QString()}}}};
        }
        if (method == QLatin1String("state.snapshot")) {
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("spaces"), QJsonArray()},
                                                            {QStringLiteral("terminals"), QJsonArray()}}}};
        }
        if (method == QLatin1String("worktree.list")) {
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("worktrees"),
                                                             QJsonArray {worktreeObject(QStringLiteral("t3"), QStringLiteral("/wt/a"), QString()),
                                                                         worktreeObject(QStringLiteral("t7"), QStringLiteral("/wt/b"),
                                                                                        QStringLiteral("main"))}}}}};
        }
        if (method == QLatin1String("worktree.set")) {
            if (path == QLatin1String("/nao-git")) {
                return errorReply(id, QStringLiteral("bad_request"), QStringLiteral("o caminho não é um repositório git"));
            }
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("worktrees"),
                                                             QJsonArray {worktreeObject(params.value(QStringLiteral("terminalId")).toString(),
                                                                                        path, params.value(QStringLiteral("base")).toString())}}}}};
        }
        if (method == QLatin1String("worktree.clear")) {
            return {{QStringLiteral("id"), id}, {QStringLiteral("result"), QJsonObject {{QStringLiteral("worktrees"), QJsonArray()}}}};
        }
        return {{QStringLiteral("id"), id}, {QStringLiteral("result"), QJsonObject()}};
    }
};

struct Fixture {
    Fixture()
        : socketPath(dir.filePath(QStringLiteral("fake.sock")))
        , server(socketPath)
    {
        qputenv("BELKA_SOCKET_PATH", socketPath.toLocal8Bit());
        agentBackend.start();
    }

    QTemporaryDir dir;
    QString socketPath;
    FakeWorktreeServer server;
    backend::BelkaBackend agentBackend;
};

}

class TstWorktreeBackend : public QObject {
    Q_OBJECT

private slots:
    void supportsAgentWorktrees();
    void listSendsSpaceAndParsesWorktrees();
    void setSendsTerminalPathAndBase();
    void setWithoutBaseSendsEmptyBase();
    void clearSendsTerminalAndPath();
    void notGitRepositoryBecomesError();
    void changedEventBecomesSignal();
};

void TstWorktreeBackend::supportsAgentWorktrees()
{
    Fixture fixture;
    QVERIFY(fixture.agentBackend.supportsAgentWorktrees());
}

void TstWorktreeBackend::listSendsSpaceAndParsesWorktrees()
{
    Fixture fixture;
    QList<protocol::AgentWorktree> listed;
    bool ok = false;
    fixture.agentBackend.listAgentWorktrees(QStringLiteral("s1"),
                                            [&](bool success, const QList<protocol::AgentWorktree>& worktrees, const QString&) {
                                                ok = success;
                                                listed = worktrees;
                                            });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("worktree.list")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("spaceId")).toString(), QStringLiteral("s1"));
    QCOMPARE(listed.size(), 2);
    QCOMPARE(listed.at(0).terminalId, QStringLiteral("t3"));
    QCOMPARE(listed.at(0).path, QStringLiteral("/wt/a"));
    QVERIFY(listed.at(0).base.isEmpty());
    QCOMPARE(listed.at(1).terminalId, QStringLiteral("t7"));
    QCOMPARE(listed.at(1).base, QStringLiteral("main"));
}

void TstWorktreeBackend::setSendsTerminalPathAndBase()
{
    Fixture fixture;
    QList<protocol::AgentWorktree> result;
    bool ok = false;
    fixture.agentBackend.setAgentWorktree(QStringLiteral("t3"), QStringLiteral("/wt/a"), QStringLiteral("main"),
                                          [&](bool success, const QList<protocol::AgentWorktree>& worktrees, const QString&) {
                                              ok = success;
                                              result = worktrees;
                                          });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("worktree.set")).value(QStringLiteral("params")).toObject();
    QCOMPARE(params.value(QStringLiteral("terminalId")).toString(), QStringLiteral("t3"));
    QCOMPARE(params.value(QStringLiteral("path")).toString(), QStringLiteral("/wt/a"));
    QCOMPARE(params.value(QStringLiteral("base")).toString(), QStringLiteral("main"));
    QCOMPARE(result.size(), 1);
    QCOMPARE(result.first().base, QStringLiteral("main"));
}

void TstWorktreeBackend::setWithoutBaseSendsEmptyBase()
{
    Fixture fixture;
    bool ok = false;
    fixture.agentBackend.setAgentWorktree(QStringLiteral("t3"), QStringLiteral("/wt/a"), QString(),
                                          [&ok](bool success, const QList<protocol::AgentWorktree>&, const QString&) { ok = success; });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("worktree.set")).value(QStringLiteral("params")).toObject();
    QVERIFY(params.contains(QStringLiteral("base")));
    QVERIFY(params.value(QStringLiteral("base")).toString().isEmpty());
}

void TstWorktreeBackend::clearSendsTerminalAndPath()
{
    Fixture fixture;
    bool ok = false;
    fixture.agentBackend.clearAgentWorktree(QStringLiteral("t3"), QStringLiteral("/wt/a"),
                                            [&ok](bool success, const QList<protocol::AgentWorktree>&, const QString&) { ok = success; });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("worktree.clear")).value(QStringLiteral("params")).toObject();
    QCOMPARE(params.value(QStringLiteral("terminalId")).toString(), QStringLiteral("t3"));
    QCOMPARE(params.value(QStringLiteral("path")).toString(), QStringLiteral("/wt/a"));
}

void TstWorktreeBackend::notGitRepositoryBecomesError()
{
    Fixture fixture;
    bool called = false;
    bool ok = true;
    QString error;
    fixture.agentBackend.setAgentWorktree(QStringLiteral("t3"), QStringLiteral("/nao-git"), QString(),
                                          [&](bool success, const QList<protocol::AgentWorktree>&, const QString& message) {
                                              called = true;
                                              ok = success;
                                              error = message;
                                          });
    QVERIFY(QTest::qWaitFor([&called] { return called; }, 5000));
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("o caminho não é um repositório git"));
}

void TstWorktreeBackend::changedEventBecomesSignal()
{
    Fixture fixture;
    QVERIFY(QTest::qWaitFor([&fixture] { return fixture.server.hasClient() && fixture.agentBackend.isConnected(); }, 5000));
    QStringList changedSpaces;
    QObject::connect(&fixture.agentBackend, &backend::AgentBackend::agentWorktreesChanged, &fixture.agentBackend,
                     [&changedSpaces](const QString& spaceId) { changedSpaces.append(spaceId); });

    fixture.server.emitEvent(QStringLiteral("worktree.changed"), {{QStringLiteral("spaceId"), QStringLiteral("s1")}});
    QTRY_COMPARE(changedSpaces.size(), 1);
    QCOMPARE(changedSpaces.first(), QStringLiteral("s1"));
}

QTEST_GUILESS_MAIN(TstWorktreeBackend)
#include "tst_worktreebackend.moc"
