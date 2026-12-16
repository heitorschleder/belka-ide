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

QJsonObject activityObject(const QString& id, const QString& text, bool current)
{
    protocol::Activity activity;
    activity.id = id;
    activity.terminalId = QStringLiteral("t3");
    activity.spaceId = QStringLiteral("s1");
    activity.text = text;
    activity.author = QStringLiteral("t3");
    activity.current = current;
    activity.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    activity.updatedAt = activity.createdAt;
    return protocol::toJson(activity);
}

QJsonObject errorReply(qint64 id, const QString& code, const QString& message)
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("error"), QJsonObject {{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}};
}

class FakeActivityServer {
public:
    explicit FakeActivityServer(const QString& path)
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
        const QString activityId = params.value(QStringLiteral("activityId")).toString();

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
        if (method == QLatin1String("activity.list")) {
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("activities"),
                                                             QJsonArray {activityObject(QStringLiteral("a1"), QStringLiteral("Revisar"), false),
                                                                         activityObject(QStringLiteral("a2"), QStringLiteral("Testar"), true)}}}}};
        }
        if (method == QLatin1String("activity.create")) {
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), activityObject(QStringLiteral("a5"), params.value(QStringLiteral("text")).toString(), false)}};
        }
        if (method == QLatin1String("activity.start")) {
            if (activityId == QLatin1String("a9")) {
                return errorReply(id, QStringLiteral("forbidden"), QStringLiteral("atividade de outro terminal"));
            }
            return {{QStringLiteral("id"), id}, {QStringLiteral("result"), activityObject(activityId, QStringLiteral("Testar"), true)}};
        }
        if (method == QLatin1String("activity.done")) {
            if (activityId == QLatin1String("a9")) {
                return errorReply(id, QStringLiteral("forbidden"), QStringLiteral("atividade de outro terminal"));
            }
            return {{QStringLiteral("id"), id}, {QStringLiteral("result"), QJsonObject {{QStringLiteral("undoToken"), QStringLiteral("u2")}}}};
        }
        if (method == QLatin1String("activity.undo")) {
            return {{QStringLiteral("id"), id}, {QStringLiteral("result"), activityObject(QStringLiteral("a2"), QStringLiteral("Testar"), false)}};
        }
        if (method == QLatin1String("activity.delete")) {
            if (activityId == QLatin1String("a9")) {
                return errorReply(id, QStringLiteral("forbidden"), QStringLiteral("atividade de outro terminal"));
            }
            return {{QStringLiteral("id"), id}, {QStringLiteral("result"), QJsonObject()}};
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
    FakeActivityServer server;
    backend::BelkaBackend agentBackend;
};

}

class TstActivityBackend : public QObject {
    Q_OBJECT

private slots:
    void supportsActivities();
    void listSendsSpaceAndParsesActivities();
    void createSendsTerminalAndText();
    void startSendsActivityId();
    void doneReturnsUndoTokenAsId();
    void undoRestoresActivity();
    void deleteSendsActivityIdWithoutUndo();
    void forbiddenBecomesError();
    void changedAndRemovedEventsBecomeSignals();
};

void TstActivityBackend::supportsActivities()
{
    Fixture fixture;
    QVERIFY(fixture.agentBackend.supportsActivities());
}

void TstActivityBackend::listSendsSpaceAndParsesActivities()
{
    Fixture fixture;
    QList<protocol::Activity> listed;
    bool ok = false;
    fixture.agentBackend.listActivities(QStringLiteral("s1"), [&](bool success, const QList<protocol::Activity>& activities, const QString&) {
        ok = success;
        listed = activities;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("activity.list")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("spaceId")).toString(), QStringLiteral("s1"));
    QCOMPARE(listed.size(), 2);
    QCOMPARE(listed.at(0).id, QStringLiteral("a1"));
    QVERIFY(!listed.at(0).current);
    QCOMPARE(listed.at(1).id, QStringLiteral("a2"));
    QVERIFY(listed.at(1).current);
}

void TstActivityBackend::createSendsTerminalAndText()
{
    Fixture fixture;
    protocol::Activity created;
    bool ok = false;
    fixture.agentBackend.createActivity(QStringLiteral("t3"), QStringLiteral("Escrever testes"),
                                        [&](bool success, const protocol::Activity& activity, const QString&) {
                                            ok = success;
                                            created = activity;
                                        });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("activity.create")).value(QStringLiteral("params")).toObject();
    QCOMPARE(params.value(QStringLiteral("terminalId")).toString(), QStringLiteral("t3"));
    QCOMPARE(params.value(QStringLiteral("text")).toString(), QStringLiteral("Escrever testes"));
    QCOMPARE(created.id, QStringLiteral("a5"));
    QCOMPARE(created.text, QStringLiteral("Escrever testes"));
}

void TstActivityBackend::startSendsActivityId()
{
    Fixture fixture;
    protocol::Activity started;
    bool ok = false;
    fixture.agentBackend.startActivity(QStringLiteral("a1"), [&](bool success, const protocol::Activity& activity, const QString&) {
        ok = success;
        started = activity;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("activity.start")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("activityId")).toString(), QStringLiteral("a1"));
    QCOMPARE(started.id, QStringLiteral("a1"));
    QVERIFY(started.current);
}

void TstActivityBackend::doneReturnsUndoTokenAsId()
{
    Fixture fixture;
    QString undoToken;
    bool ok = false;
    fixture.agentBackend.doneActivity(QStringLiteral("a1"), [&](bool success, const QString& id, const QString&) {
        ok = success;
        undoToken = id;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("activity.done")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("activityId")).toString(), QStringLiteral("a1"));
    QCOMPARE(undoToken, QStringLiteral("u2"));
}

void TstActivityBackend::undoRestoresActivity()
{
    Fixture fixture;
    protocol::Activity restored;
    bool ok = false;
    fixture.agentBackend.undoActivity(QStringLiteral("u2"), [&](bool success, const protocol::Activity& activity, const QString&) {
        ok = success;
        restored = activity;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("activity.undo")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("undoToken")).toString(), QStringLiteral("u2"));
    QCOMPARE(restored.id, QStringLiteral("a2"));
}

void TstActivityBackend::deleteSendsActivityIdWithoutUndo()
{
    Fixture fixture;
    QString deletedId;
    bool ok = false;
    fixture.agentBackend.deleteActivity(QStringLiteral("a1"), [&](bool success, const QString& id, const QString&) {
        ok = success;
        deletedId = id;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    QCOMPARE(fixture.server.lastRequest(QStringLiteral("activity.delete")).value(QStringLiteral("params")).toObject()
                 .value(QStringLiteral("activityId")).toString(), QStringLiteral("a1"));
    QCOMPARE(deletedId, QStringLiteral("a1"));
}

void TstActivityBackend::forbiddenBecomesError()
{
    Fixture fixture;
    bool called = false;
    bool ok = true;
    QString error;
    fixture.agentBackend.startActivity(QStringLiteral("a9"), [&](bool success, const protocol::Activity&, const QString& message) {
        called = true;
        ok = success;
        error = message;
    });
    QVERIFY(QTest::qWaitFor([&called] { return called; }, 5000));
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("atividade de outro terminal"));
}

void TstActivityBackend::changedAndRemovedEventsBecomeSignals()
{
    Fixture fixture;
    QVERIFY(QTest::qWaitFor([&fixture] { return fixture.server.hasClient() && fixture.agentBackend.isConnected(); }, 5000));
    QList<protocol::Activity> changes;
    QStringList removedIds;
    QStringList removedByTerminal;
    QObject::connect(&fixture.agentBackend, &backend::AgentBackend::activityChanged, &fixture.agentBackend,
                     [&changes](const protocol::Activity& activity) { changes.append(activity); });
    QObject::connect(&fixture.agentBackend, &backend::AgentBackend::activityRemoved, &fixture.agentBackend,
                     [&removedIds, &removedByTerminal](const QString& activityId, const QString& terminalId, const QString& text,
                                                       const QString& byTerminalId) {
                         removedIds.append(activityId);
                         removedByTerminal.append(terminalId + QLatin1Char('|') + text + QLatin1Char('|') + byTerminalId);
                     });

    fixture.server.emitEvent(QStringLiteral("activity.changed"),
                             {{QStringLiteral("activity"), activityObject(QStringLiteral("a7"), QStringLiteral("Nova"), true)}});
    QTRY_COMPARE(changes.size(), 1);
    QCOMPARE(changes.first().id, QStringLiteral("a7"));
    QVERIFY(changes.first().current);

    fixture.server.emitEvent(QStringLiteral("activity.removed"),
                             {{QStringLiteral("activityId"), QStringLiteral("a7")},
                              {QStringLiteral("terminalId"), QStringLiteral("t3")},
                              {QStringLiteral("text"), QStringLiteral("Nova")},
                              {QStringLiteral("byTerminalId"), QString()}});
    QTRY_COMPARE(removedIds.size(), 1);
    QCOMPARE(removedIds.first(), QStringLiteral("a7"));
    QCOMPARE(removedByTerminal.first(), QStringLiteral("t3|Nova|"));
}

QTEST_GUILESS_MAIN(TstActivityBackend)
#include "tst_activitybackend.moc"
