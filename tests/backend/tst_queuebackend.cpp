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

QJsonObject noteObject(const QString& id, int queuePosition)
{
    protocol::Note note;
    note.id = id;
    note.boardId = QStringLiteral("s1");
    note.title = QStringLiteral("Post-it %1").arg(id);
    note.queuePosition = queuePosition;
    note.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    note.updatedAt = note.createdAt;
    return protocol::toJson(note);
}

QJsonObject errorReply(qint64 id, const QString& code, const QString& message)
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("error"), QJsonObject {{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}};
}

class FakeQueueServer {
public:
    explicit FakeQueueServer(const QString& path)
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
        const QString noteId = params.value(QStringLiteral("noteId")).toString();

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
        if (method == QLatin1String("note.enqueue") || method == QLatin1String("note.reorder")
            || method == QLatin1String("note.dequeue")) {
            if (noteId == QLatin1String("n9")) {
                return errorReply(id, QStringLiteral("forbidden"), QStringLiteral("post-it de outro quadro"));
            }
            return {{QStringLiteral("id"), id},
                    {QStringLiteral("result"), QJsonObject {{QStringLiteral("notes"),
                                                             QJsonArray {noteObject(QStringLiteral("n1"), 1),
                                                                         noteObject(QStringLiteral("n2"), 2)}}}}};
        }
        return errorReply(id, QStringLiteral("bad_request"), QStringLiteral("método desconhecido"));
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
    FakeQueueServer server;
    backend::BelkaBackend agentBackend;
};

}

class TstQueueBackend : public QObject {
    Q_OBJECT

private slots:
    void supportsNotes();
    void enqueueSendsNoteIdAndParsesNotes();
    void reorderSendsNoteIdAndPosition();
    void dequeueSendsNoteIdAndPosition();
    void forbiddenBecomesError();
};

void TstQueueBackend::supportsNotes()
{
    Fixture fixture;
    QVERIFY(fixture.agentBackend.supportsNotes());
}

void TstQueueBackend::enqueueSendsNoteIdAndParsesNotes()
{
    Fixture fixture;
    QList<protocol::Note> changed;
    bool ok = false;
    fixture.agentBackend.enqueueNote(QStringLiteral("n1"), [&](bool success, const QList<protocol::Note>& notes, const QString&) {
        ok = success;
        changed = notes;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject request = fixture.server.lastRequest(QStringLiteral("note.enqueue"));
    QCOMPARE(request.value(QStringLiteral("params")).toObject().value(QStringLiteral("noteId")).toString(), QStringLiteral("n1"));
    QCOMPARE(changed.size(), 2);
    QCOMPARE(changed.at(0).id, QStringLiteral("n1"));
    QCOMPARE(changed.at(0).queuePosition, 1);
    QCOMPARE(changed.at(1).id, QStringLiteral("n2"));
    QCOMPARE(changed.at(1).queuePosition, 2);
}

void TstQueueBackend::reorderSendsNoteIdAndPosition()
{
    Fixture fixture;
    QList<protocol::Note> changed;
    bool ok = false;
    fixture.agentBackend.reorderNote(QStringLiteral("n2"), 1, [&](bool success, const QList<protocol::Note>& notes, const QString&) {
        ok = success;
        changed = notes;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("note.reorder")).value(QStringLiteral("params")).toObject();
    QCOMPARE(params.value(QStringLiteral("noteId")).toString(), QStringLiteral("n2"));
    QCOMPARE(params.value(QStringLiteral("position")).toInt(), 1);
    QCOMPARE(changed.size(), 2);
    QCOMPARE(changed.at(1).queuePosition, 2);
}

void TstQueueBackend::dequeueSendsNoteIdAndPosition()
{
    Fixture fixture;
    QList<protocol::Note> changed;
    bool ok = false;
    fixture.agentBackend.dequeueNote(QStringLiteral("n1"), 40, 60, [&](bool success, const QList<protocol::Note>& notes, const QString&) {
        ok = success;
        changed = notes;
    });
    QVERIFY(QTest::qWaitFor([&ok] { return ok; }, 5000));
    const QJsonObject params = fixture.server.lastRequest(QStringLiteral("note.dequeue")).value(QStringLiteral("params")).toObject();
    QCOMPARE(params.value(QStringLiteral("noteId")).toString(), QStringLiteral("n1"));
    QCOMPARE(params.value(QStringLiteral("x")).toInt(), 40);
    QCOMPARE(params.value(QStringLiteral("y")).toInt(), 60);
    QCOMPARE(changed.size(), 2);
}

void TstQueueBackend::forbiddenBecomesError()
{
    Fixture fixture;
    bool called = false;
    bool ok = true;
    QString error;
    fixture.agentBackend.enqueueNote(QStringLiteral("n9"), [&](bool success, const QList<protocol::Note>&, const QString& message) {
        called = true;
        ok = success;
        error = message;
    });
    QVERIFY(QTest::qWaitFor([&called] { return called; }, 5000));
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("post-it de outro quadro"));
}

QTEST_GUILESS_MAIN(TstQueueBackend)

#include "tst_queuebackend.moc"
