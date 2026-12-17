#include "app/serverrestart.h"

#include "backend/belkabackend.h"
#include "theme/theme.h"

#include <QCoreApplication>

namespace belka::app {

namespace {

QString statusLabel(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working: return QStringLiteral("trabalhando");
    case herdr::AgentStatus::Blocked: return QStringLiteral("bloqueado");
    case herdr::AgentStatus::Done: return QStringLiteral("concluído");
    default: return QStringLiteral("ocioso");
    }
}

QColor statusColor(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working: return theme::statusWorking;
    case herdr::AgentStatus::Blocked: return theme::statusBlocked;
    case herdr::AgentStatus::Done: return theme::statusDone;
    default: return theme::statusIdle;
    }
}

QString spaceName(const herdr::Snapshot& snapshot, const QString& workspaceId)
{
    for (const herdr::Workspace& workspace : snapshot.workspaces) {
        if (workspace.id == workspaceId)
            return workspace.label;
    }
    return {};
}

}

ServerNotice serverNotice(bool connected, bool restarting, bool outdated, const QString& serverVersion,
                          const QString& windowVersion)
{
    if (restarting)
        return {QStringLiteral("Reiniciando servidor…"), true};
    if (connected && outdated) {
        const QString running = serverVersion.isEmpty() ? QStringLiteral("anterior") : serverVersion;
        return {QStringLiteral("Servidor %1 · reiniciar para %2").arg(running, windowVersion), false};
    }
    return {};
}

LiveTerminals liveTerminals(const herdr::Snapshot& snapshot)
{
    LiveTerminals live;
    for (const herdr::Agent& agent : snapshot.agents) {
        if (!agent.alive)
            continue;
        ++live.alive;
        if (agent.status == herdr::AgentStatus::Working)
            ++live.working;
    }
    return live;
}

QString restartButtonText(int working)
{
    if (working > 0)
        return QStringLiteral("Reiniciar mesmo assim (%1 trabalhando)").arg(working);
    return QStringLiteral("Reiniciar servidor");
}

ConfirmRequest restartRequest(const herdr::Snapshot& snapshot, bool outdated, const QString& serverVersion,
                              const QString& windowVersion)
{
    ConfirmRequest request;
    request.title = QStringLiteral("Reiniciar o servidor");
    request.text = outdated
        ? QStringLiteral("O servidor em execução é de uma versão anterior. Reinicie para usar as novidades.")
        : QStringLiteral("Reinicia o belka-server. Use para destravar um servidor com problema.");
    request.informative = QStringLiteral("Em execução: %1 · Esta janela: %2")
                              .arg(serverVersion.isEmpty() ? QStringLiteral("desconhecida") : serverVersion,
                                   windowVersion.isEmpty() ? QStringLiteral("desconhecida") : windowVersion);
    request.tone = DialogTone::Warning;
    request.cancelText = QStringLiteral("Agora não");

    const LiveTerminals live = liveTerminals(snapshot);
    request.listHeading = live.alive == 0 ? QStringLiteral("Nenhum terminal aberto será encerrado.")
                                          : QStringLiteral("Estes terminais vão ser encerrados:");
    for (const herdr::Agent& agent : snapshot.agents) {
        if (!agent.alive)
            continue;
        const QString space = spaceName(snapshot, agent.workspaceId);
        ConfirmRow row;
        row.label = space.isEmpty() ? agent.title : QStringLiteral("%1 · %2").arg(agent.title, space);
        row.color = statusColor(agent.status);
        row.status = statusLabel(agent.status);
        row.highlighted = agent.status == herdr::AgentStatus::Working;
        request.rows.append(row);
    }

    request.footnote = QStringLiteral("Arquivos, worktrees, quadro e atividades ficam. A conversa dos agentes pode "
                                      "ser retomada (no Claude Code, claude --resume).");
    request.confirmText = restartButtonText(live.working);
    return request;
}

void askRestartServer(QWidget* parent, backend::BelkaBackend* backend)
{
    const ConfirmRequest request = restartRequest(backend->snapshot(), backend->outdated(),
                                                  backend->serverVersion(),
                                                  QCoreApplication::applicationVersion());
    if (askConfirmation(parent, request))
        backend->restartServer();
}

}
