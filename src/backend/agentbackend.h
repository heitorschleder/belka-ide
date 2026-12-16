#pragma once

#include "herdr/herdrtypes.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace belka::backend {

using Done = std::function<void(bool ok, const QString& id, const QString& error)>;

class AgentBackend : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    virtual QString name() const = 0;
    virtual void start() = 0;
    virtual bool isConnected() const = 0;
    virtual const herdr::Snapshot& snapshot() const = 0;

    virtual QStringList attachCommand(const QString& paneId) const = 0;

    virtual void createSpace(const QString& name, const QString& cwd, Done done) = 0;
    virtual void renameSpace(const QString& workspaceId, const QString& name, Done done) = 0;
    virtual bool supportsSpaceConfig() const { return false; }
    virtual void configureSpace(const QString& workspaceId, const QStringList& worktreePatterns, Done done)
    {
        Q_UNUSED(worktreePatterns);
        done(false, workspaceId, QStringLiteral("não suportado neste servidor"));
    }
    virtual void createTerminal(const QString& workspaceId, const QString& name, const QString& cwd,
                                const QString& agentKind, Done done) = 0;
    virtual void renameTerminal(const QString& paneId, const QString& name, Done done) = 0;
    virtual void prompt(const QString& paneId, const QString& text, Done done) = 0;

    virtual bool supportsPlainTerminals() const { return false; }
    virtual void restartTerminal(const QString& paneId, bool resume, Done done)
    {
        Q_UNUSED(paneId);
        Q_UNUSED(resume);
        done(false, {}, QStringLiteral("não suportado por este backend"));
    }
    virtual void closeTerminal(const QString& paneId, Done done)
    {
        Q_UNUSED(paneId);
        done(false, {}, QStringLiteral("não suportado por este backend"));
    }
    virtual bool supportsSpaceClose() const { return false; }
    virtual void closeSpace(const QString& workspaceId, Done done)
    {
        Q_UNUSED(workspaceId);
        done(false, {}, QStringLiteral("não suportado por este backend"));
    }
    virtual void shutdownServer(Done done) { done(false, {}, QStringLiteral("não suportado por este backend")); }

signals:
    void connectedChanged(bool connected);
    void snapshotChanged();
    void agentStatusChanged(const QString& paneId, belka::herdr::AgentStatus status);
    void errorOccurred(const QString& message);
};

}
