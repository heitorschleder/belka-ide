#include "server/controlserver.h"

#include "protocol/protocol.h"
#include "server/serverstate.h"
#include "server/terminalsession.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QLockFile>

namespace belka::server {

namespace {

using Response = Result<QJsonObject>;

Response fail(const QString& code, const QString& message)
{
    return Response::failure(code, message);
}

Response ok(const QJsonObject& result)
{
    return Response::success(result);
}

template <typename T, typename Convert>
Response mapped(const Result<T>& result, Convert convert)
{
    if (!result.ok()) {
        return fail(result.code, result.message);
    }
    return ok(convert(result.value));
}

QJsonObject emptyObject(const Empty&)
{
    return {};
}

QJsonObject spaceObject(const protocol::Space& space)
{
    return protocol::toJson(space);
}

QJsonObject terminalObject(const protocol::Terminal& terminal)
{
    return protocol::toJson(terminal);
}

QJsonObject envelope(const QJsonValue& id, const Response& response)
{
    if (response.ok()) {
        return {{QStringLiteral("id"), id}, {QStringLiteral("result"), response.value}};
    }
    return {{QStringLiteral("id"), id},
            {QStringLiteral("error"),
             QJsonObject {{QStringLiteral("code"), response.code}, {QStringLiteral("message"), response.message}}}};
}

QString text(const QJsonObject& params, const QString& key)
{
    return params.value(key).toString();
}

int integer(const QJsonObject& params, const QString& key, int fallback = 0)
{
    return params.value(key).toInt(fallback);
}

QStringList stringList(const QJsonObject& params, const QString& key)
{
    QStringList list;
    for (const QJsonValue& value : params.value(key).toArray()) {
        list.append(value.toString());
    }
    return list;
}

bool inOwnSpace(const ServerState& state, const ClientScope& scope, const QString& terminalId)
{
    const Result<protocol::Terminal> terminal = state.findTerminal(terminalId);
    return terminal.ok() && terminal.value.spaceId == scope.spaceId;
}

QString forbiddenReason(const ServerState& state, const ClientScope& scope, const QString& method,
                        const QJsonObject& params)
{
    if (!scope.identified) {
        return {};
    }
    static const QStringList windowOnly {
        QStringLiteral("space.create"),     QStringLiteral("space.rename"),    QStringLiteral("space.close"),
        QStringLiteral("terminal.create"),  QStringLiteral("terminal.close"),  QStringLiteral("terminal.restart"),
        QStringLiteral("server.shutdown"),  QStringLiteral("space.configure"),
    };
    if (windowOnly.contains(method)) {
        return QStringLiteral("só a janela pode fazer isso");
    }
    static const QStringList terminalScoped {
        QStringLiteral("terminal.read"), QStringLiteral("terminal.attach"), QStringLiteral("terminal.resize"),
        QStringLiteral("agent.prompt"),  QStringLiteral("terminal.rename"),
    };
    if (terminalScoped.contains(method)) {
        return inOwnSpace(state, scope, text(params, QStringLiteral("terminalId")))
                   ? QString()
                   : QStringLiteral("fora do space deste terminal");
    }
    if (method == QLatin1String("agent.report") && text(params, QStringLiteral("terminalId")) != scope.terminalId) {
        return QStringLiteral("só vale para o próprio terminal");
    }
    return {};
}

protocol::Snapshot visibleSnapshot(const ServerState& state, const ClientScope& scope)
{
    const protocol::Snapshot all = state.snapshot();
    if (!scope.identified) {
        return all;
    }
    protocol::Snapshot visible;
    for (const protocol::Space& space : all.spaces) {
        if (space.id == scope.spaceId) {
            visible.spaces.append(space);
        }
    }
    for (const protocol::Terminal& terminal : all.terminals) {
        if (terminal.spaceId == scope.spaceId) {
            visible.terminals.append(terminal);
        }
    }
    return visible;
}

QString eventSpaceId(const ServerState& state, const QString& event, const QJsonObject& data)
{
    if (event == QLatin1String("space.created") || event == QLatin1String("space.updated")) {
        return text(data, QStringLiteral("id"));
    }
    if (event == QLatin1String("terminal.status_changed")) {
        const Result<protocol::Terminal> terminal = state.findTerminal(text(data, QStringLiteral("terminalId")));
        return terminal.ok() ? terminal.value.spaceId : QString();
    }
    return text(data, QStringLiteral("spaceId"));
}

bool visibleTo(const ServerState& state, const ClientScope& scope, const QString& event, const QJsonObject& data)
{
    return !scope.identified || eventSpaceId(state, event, data) == scope.spaceId;
}

Response dispatch(ServerState& state, const ClientScope& scope, const QString& method, const QJsonObject& params)
{
    if (method == QLatin1String("server.info")) {
        return ok({{QStringLiteral("version"), QLatin1String(kServerVersion)},
                   {QStringLiteral("protocol"), protocol::kVersion},
                   {QStringLiteral("pid"), static_cast<int>(QCoreApplication::applicationPid())}});
    }
    if (method == QLatin1String("server.shutdown")) {
        state.shutdown();
        return ok({});
    }
    if (method == QLatin1String("state.snapshot")) {
        return ok(protocol::toJson(visibleSnapshot(state, scope)));
    }
    if (method == QLatin1String("space.create")) {
        return mapped(state.createSpace(text(params, QStringLiteral("name")), text(params, QStringLiteral("cwd"))),
                      spaceObject);
    }
    if (method == QLatin1String("space.rename")) {
        return mapped(state.renameSpace(text(params, QStringLiteral("spaceId")), text(params, QStringLiteral("name"))),
                      spaceObject);
    }
    if (method == QLatin1String("space.configure")) {
        return mapped(state.configureSpace(text(params, QStringLiteral("spaceId")), stringList(params, QStringLiteral("worktreePatterns"))),
                      spaceObject);
    }
    if (method == QLatin1String("space.close")) {
        return mapped(state.closeSpace(text(params, QStringLiteral("spaceId"))), emptyObject);
    }
    if (method == QLatin1String("terminal.create")) {
        const QStringList command = stringList(params, QStringLiteral("command"));
        return mapped(state.createTerminal(text(params, QStringLiteral("spaceId")), text(params, QStringLiteral("name")),
                                           text(params, QStringLiteral("cwd")), command,
                                           integer(params, QStringLiteral("cols")),
                                           integer(params, QStringLiteral("rows"))),
                      terminalObject);
    }
    if (method == QLatin1String("terminal.rename")) {
        return mapped(state.renameTerminal(text(params, QStringLiteral("terminalId")), text(params, QStringLiteral("name"))),
                      terminalObject);
    }
    if (method == QLatin1String("terminal.close")) {
        return mapped(state.closeTerminal(text(params, QStringLiteral("terminalId"))), emptyObject);
    }
    if (method == QLatin1String("terminal.resize")) {
        return mapped(state.resizeTerminal(text(params, QStringLiteral("terminalId")),
                                           integer(params, QStringLiteral("cols")),
                                           integer(params, QStringLiteral("rows"))),
                      emptyObject);
    }
    if (method == QLatin1String("terminal.restart")) {
        return mapped(state.restartTerminal(text(params, QStringLiteral("terminalId")),
                                            params.value(QStringLiteral("resume")).toBool(false),
                                            integer(params, QStringLiteral("cols")),
                                            integer(params, QStringLiteral("rows"))),
                      terminalObject);
    }
    if (method == QLatin1String("terminal.read")) {
        return mapped(state.readTerminal(text(params, QStringLiteral("terminalId")),
                                         integer(params, QStringLiteral("lines"), 50)),
                      [](const QString& screen) { return QJsonObject {{QStringLiteral("text"), screen}}; });
    }
    if (method == QLatin1String("agent.prompt")) {
        return mapped(state.prompt(text(params, QStringLiteral("terminalId")), text(params, QStringLiteral("text"))),
                      emptyObject);
    }
    if (method == QLatin1String("agent.report")) {
        return mapped(state.report(text(params, QStringLiteral("terminalId")), text(params, QStringLiteral("status")),
                                   text(params, QStringLiteral("agentSession"))),
                      emptyObject);
    }
    return fail(QStringLiteral("bad_request"), QStringLiteral("método desconhecido: %1").arg(method));
}

}

ControlServer::ControlServer(ServerState* state, QObject* parent) : QObject(parent), m_state(state)
{
    connect(&m_server, &QLocalServer::newConnection, this, &ControlServer::acceptConnection);
    connect(m_state, &ServerState::spaceCreated, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("space.created"), data); });
    connect(m_state, &ServerState::spaceUpdated, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("space.updated"), data); });
    connect(m_state, &ServerState::spaceClosed, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("space.closed"), data); });
    connect(m_state, &ServerState::terminalCreated, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("terminal.created"), data); });
    connect(m_state, &ServerState::terminalUpdated, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("terminal.updated"), data); });
    connect(m_state, &ServerState::terminalClosed, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("terminal.closed"), data); });
    connect(m_state, &ServerState::terminalStatusChanged, this,
            [this](const QJsonObject& data) { broadcast(QStringLiteral("terminal.status_changed"), data); });
}

ControlServer::~ControlServer()
{
    m_server.close();
}

bool ControlServer::start(const QString& socketPath, QString* errorMessage)
{
    const QString directory = QFileInfo(socketPath).absolutePath();
    if (!QDir().mkpath(directory)) {
        *errorMessage = QStringLiteral("não foi possível criar a pasta %1").arg(directory);
        return false;
    }
    QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    m_lock = std::make_unique<QLockFile>(directory + QStringLiteral("/belka.lock"));
    if (!m_lock->tryLock(0)) {
        m_lock.reset();
        *errorMessage = QStringLiteral("outra instância do belka-server já está rodando");
        return false;
    }

    QLocalServer::removeServer(socketPath);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(socketPath)) {
        *errorMessage = m_server.errorString();
        return false;
    }
    return true;
}

void ControlServer::acceptConnection()
{
    while (QLocalSocket* socket = m_server.nextPendingConnection()) {
        socket->setParent(this);
        m_clients.insert(socket, Client {});
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] { readFrom(socket); });
        connect(socket, &QLocalSocket::disconnected, this, [this, socket] { dropClient(socket); });
        readFrom(socket);
    }
}

void ControlServer::readFrom(QLocalSocket* socket)
{
    auto it = m_clients.find(socket);
    if (it == m_clients.end()) {
        return;
    }
    it->buffer.append(socket->readAll());
    for (;;) {
        it = m_clients.find(socket);
        if (it == m_clients.end()) {
            return;
        }
        const qsizetype newline = it->buffer.indexOf('\n');
        if (newline < 0) {
            return;
        }
        const QByteArray line = it->buffer.left(newline);
        it->buffer.remove(0, newline + 1);
        if (line.trimmed().isEmpty()) {
            continue;
        }
        if (handleLine(socket, line)) {
            return;
        }
    }
}

bool ControlServer::handleLine(QLocalSocket* socket, const QByteArray& line)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        send(socket, envelope(QJsonValue(), fail(QStringLiteral("bad_request"), QStringLiteral("JSON inválido"))));
        return false;
    }
    const QJsonObject request = document.object();
    const QJsonValue id = request.value(QStringLiteral("id"));
    const QString method = request.value(QStringLiteral("method")).toString();
    const QJsonObject params = request.value(QStringLiteral("params")).toObject();

    if (method == QLatin1String("session.identify")) {
        identify(socket, id, params);
        return false;
    }
    const ClientScope scope = m_clients.value(socket).scope;
    const QString denial = forbiddenReason(*m_state, scope, method, params);
    if (!denial.isEmpty()) {
        send(socket, envelope(id, fail(QStringLiteral("forbidden"), denial)));
        return false;
    }
    if (method == QLatin1String("terminal.attach")) {
        return attachTerminal(socket, id, params);
    }
    if (method == QLatin1String("events.subscribe")) {
        m_clients[socket].subscribed = true;
        send(socket, envelope(id, ok({})));
        return false;
    }

    const Response response = dispatch(*m_state, scope, method, params);
    send(socket, envelope(id, response));
    if (method == QLatin1String("server.shutdown") && response.ok()) {
        socket->waitForBytesWritten(1000);
        emit shutdownRequested();
    }
    return false;
}

void ControlServer::identify(QLocalSocket* socket, const QJsonValue& id, const QJsonObject& params)
{
    Client& client = m_clients[socket];
    if (client.scope.identified) {
        send(socket, envelope(id, fail(QStringLiteral("forbidden"), QStringLiteral("conexão já identificada"))));
        return;
    }
    const Result<protocol::Terminal> terminal = m_state->terminalByToken(text(params, QStringLiteral("token")));
    if (!terminal.ok()) {
        send(socket, envelope(id, fail(terminal.code, terminal.message)));
        return;
    }
    client.scope = ClientScope {true, terminal.value.id, terminal.value.spaceId};
    send(socket, envelope(id, ok({{QStringLiteral("terminalId"), terminal.value.id},
                                  {QStringLiteral("spaceId"), terminal.value.spaceId}})));
}

bool ControlServer::attachTerminal(QLocalSocket* socket, const QJsonValue& id, const QJsonObject& params)
{
    const QString terminalId = text(params, QStringLiteral("terminalId"));
    const Result<protocol::Terminal> terminal = m_state->findTerminal(terminalId);
    if (!terminal.ok()) {
        send(socket, envelope(id, fail(terminal.code, terminal.message)));
        return false;
    }
    TerminalSession* session = m_state->liveSession(terminalId);
    if (!session) {
        send(socket, envelope(id, fail(QStringLiteral("bad_request"), QStringLiteral("terminal não está ativo"))));
        return false;
    }
    send(socket, envelope(id, ok({{QStringLiteral("terminal"), protocol::toJson(terminal.value)}})));

    const QByteArray pending = m_clients.take(socket).buffer;
    disconnect(socket, nullptr, this, nullptr);
    session->attach(socket, pending);
    return true;
}

void ControlServer::dropClient(QLocalSocket* socket)
{
    m_clients.remove(socket);
    socket->deleteLater();
}

void ControlServer::send(QLocalSocket* socket, const QJsonObject& message)
{
    socket->write(protocol::encodeLine(message));
}

void ControlServer::broadcast(const QString& event, const QJsonObject& data)
{
    const QByteArray line = protocol::encodeLine({{QStringLiteral("event"), event}, {QStringLiteral("data"), data}});
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (it->subscribed && visibleTo(*m_state, it->scope, event, data)) {
            it.key()->write(line);
        }
    }
}

}
