#include "backend/herdrbackend.h"

#include "herdr/herdrclient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

#include <functional>

namespace belka::backend {

namespace {

struct CommandResult {
    bool ok = false;
    QString out;
    QString err;

    QString failure() const
    {
        const QString text = err.isEmpty() ? out : err;
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        return lines.isEmpty() ? QString() : lines.first().trimmed();
    }
};

void runHerdr(QObject* parent, const QString& program, const QStringList& args,
              std::function<void(const CommandResult&)> done)
{
    auto* process = new QProcess(parent);
    QObject::connect(process, &QProcess::errorOccurred, process,
                     [process, done](QProcess::ProcessError error) {
                         if (error != QProcess::FailedToStart)
                             return;
                         CommandResult result;
                         result.err = process->errorString();
                         done(result);
                         process->deleteLater();
                     });
    QObject::connect(process, &QProcess::finished, process,
                     [process, done](int exitCode, QProcess::ExitStatus status) {
                         CommandResult result;
                         result.out = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
                         result.err = QString::fromUtf8(process->readAllStandardError()).trimmed();
                         result.ok = status == QProcess::NormalExit && exitCode == 0;
                         done(result);
                         process->deleteLater();
                     });
    process->start(program, args);
}

void report(const CommandResult& result, const Done& done)
{
    done(result.ok, {}, result.ok ? QString() : result.failure());
}

}

QStringList renameSpaceArgs(const QString& workspaceId, const QString& name)
{
    return {QStringLiteral("workspace"), QStringLiteral("rename"), workspaceId, name};
}

QStringList renameAgentArgs(const QString& paneId, const QString& name)
{
    return {QStringLiteral("agent"), QStringLiteral("rename"), paneId, name};
}

QStringList closeSpaceArgs(const QString& workspaceId)
{
    return {QStringLiteral("workspace"), QStringLiteral("close"), workspaceId};
}

QStringList createSpaceArgs(const QString& name, const QString& cwd)
{
    return {QStringLiteral("workspace"), QStringLiteral("create"), QStringLiteral("--label"), name,
            QStringLiteral("--cwd"), cwd, QStringLiteral("--no-focus")};
}

QStringList tabCreateArgs(const QString& workspaceId, const QString& cwd, const QString& label)
{
    return {QStringLiteral("tab"), QStringLiteral("create"), QStringLiteral("--workspace"), workspaceId,
            QStringLiteral("--cwd"), cwd, QStringLiteral("--label"), label, QStringLiteral("--no-focus")};
}

QStringList agentStartArgs(const QString& name, const QString& kind, const QString& paneId)
{
    return {QStringLiteral("agent"), QStringLiteral("start"), name, QStringLiteral("--kind"), kind,
            QStringLiteral("--pane"), paneId};
}

QStringList promptArgs(const QString& paneId, const QString& text)
{
    return {QStringLiteral("agent"), QStringLiteral("prompt"), paneId, text};
}

QString paneIdFromTabCreate(const QByteArray& stdoutJson)
{
    const QJsonDocument document = QJsonDocument::fromJson(stdoutJson);
    if (!document.isObject())
        return {};
    const QJsonObject root = document.object();
    const QJsonObject rootPane = root.value(QStringLiteral("root_pane")).toObject();
    if (rootPane.contains(QStringLiteral("pane_id")))
        return rootPane.value(QStringLiteral("pane_id")).toString();
    return root.value(QStringLiteral("pane_id")).toString();
}

struct HerdrBackend::Private {
    herdr::HerdrClient* client = nullptr;
    QString program = QStringLiteral("herdr");
};

HerdrBackend::HerdrBackend(QObject* parent) : AgentBackend(parent), d(std::make_unique<Private>())
{
    d->client = new herdr::HerdrClient(this);
    connect(d->client, &herdr::HerdrClient::connectedChanged, this, &AgentBackend::connectedChanged);
    connect(d->client, &herdr::HerdrClient::snapshotChanged, this, &AgentBackend::snapshotChanged);
    connect(d->client, &herdr::HerdrClient::agentStatusChanged, this, &AgentBackend::agentStatusChanged);
    connect(d->client, &herdr::HerdrClient::errorOccurred, this, &AgentBackend::errorOccurred);
}

HerdrBackend::~HerdrBackend() = default;

void HerdrBackend::setProgramOverride(const QString& program)
{
    d->program = program;
}

QString HerdrBackend::name() const
{
    return QStringLiteral("herdr");
}

void HerdrBackend::start()
{
    d->client->start();
}

bool HerdrBackend::isConnected() const
{
    return d->client->isConnected();
}

const herdr::Snapshot& HerdrBackend::snapshot() const
{
    return d->client->snapshot();
}

QStringList HerdrBackend::attachCommand(const QString& paneId) const
{
    return {d->program, QStringLiteral("agent"), QStringLiteral("attach"), paneId};
}

void HerdrBackend::createSpace(const QString& name, const QString& cwd, Done done)
{
    runHerdr(this, d->program, createSpaceArgs(name, cwd),
             [done](const CommandResult& result) { report(result, done); });
}

void HerdrBackend::renameSpace(const QString& workspaceId, const QString& name, Done done)
{
    runHerdr(this, d->program, renameSpaceArgs(workspaceId, name),
             [done](const CommandResult& result) { report(result, done); });
}

bool HerdrBackend::supportsSpaceClose() const
{
    return true;
}

void HerdrBackend::closeSpace(const QString& workspaceId, Done done)
{
    runHerdr(this, d->program, closeSpaceArgs(workspaceId),
             [done, workspaceId](const CommandResult& result) {
                 done(result.ok, workspaceId, result.ok ? QString() : result.failure());
             });
}

void HerdrBackend::createTerminal(const QString& workspaceId, const QString& name, const QString& cwd,
                                  const QString& agentKind, Done done)
{
    const QString program = d->program;
    runHerdr(this, program, tabCreateArgs(workspaceId, cwd, name),
             [this, program, name, agentKind, done](const CommandResult& tab) {
                 if (!tab.ok) {
                     done(false, {}, tab.failure());
                     return;
                 }
                 const QString paneId = paneIdFromTabCreate(tab.out.toUtf8());
                 if (paneId.isEmpty()) {
                     done(false, {}, QStringLiteral("saída inesperada do herdr"));
                     return;
                 }
                 if (agentKind.isEmpty()) {
                     done(true, paneId, {});
                     return;
                 }
                 runHerdr(this, program, agentStartArgs(name, agentKind, paneId),
                          [name, paneId, done](const CommandResult& start) {
                              if (start.ok)
                                  done(true, paneId, {});
                              else
                                  done(false, paneId,
                                       QStringLiteral("Aba criada, mas falha ao iniciar o agente %1: %2")
                                           .arg(name, start.failure()));
                          });
             });
}

void HerdrBackend::renameTerminal(const QString& paneId, const QString& name, Done done)
{
    runHerdr(this, d->program, renameAgentArgs(paneId, name),
             [done](const CommandResult& result) { report(result, done); });
}

void HerdrBackend::prompt(const QString& paneId, const QString& text, Done done)
{
    runHerdr(this, d->program, promptArgs(paneId, text), [done](const CommandResult& result) {
        if ((result.out + result.err).contains(QStringLiteral("agent_blocked"))) {
            done(false, {}, QStringLiteral("O agente está aguardando permissão. Responda no terminal e envie de novo."));
            return;
        }
        report(result, done);
    });
}

}
