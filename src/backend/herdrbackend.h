#pragma once

#include "backend/agentbackend.h"

#include <QByteArray>

#include <memory>

namespace belka::backend {

QStringList renameSpaceArgs(const QString& workspaceId, const QString& name);
QStringList renameAgentArgs(const QString& paneId, const QString& name);
QStringList closeSpaceArgs(const QString& workspaceId);
QStringList createSpaceArgs(const QString& name, const QString& cwd);
QStringList tabCreateArgs(const QString& workspaceId, const QString& cwd, const QString& label);
QStringList agentStartArgs(const QString& name, const QString& kind, const QString& paneId);
QStringList promptArgs(const QString& paneId, const QString& text);
QString paneIdFromTabCreate(const QByteArray& stdoutJson);

class HerdrBackend : public AgentBackend {
    Q_OBJECT

public:
    explicit HerdrBackend(QObject* parent = nullptr);
    ~HerdrBackend() override;

    void setProgramOverride(const QString& program);

    QString name() const override;
    void start() override;
    bool isConnected() const override;
    const herdr::Snapshot& snapshot() const override;

    QStringList attachCommand(const QString& paneId) const override;

    void createSpace(const QString& name, const QString& cwd, Done done) override;
    void renameSpace(const QString& workspaceId, const QString& name, Done done) override;
    void createTerminal(const QString& workspaceId, const QString& name, const QString& cwd,
                        const QString& agentKind, Done done) override;
    void renameTerminal(const QString& paneId, const QString& name, Done done) override;
    void prompt(const QString& paneId, const QString& text, Done done) override;
    bool supportsSpaceClose() const override;
    void closeSpace(const QString& workspaceId, Done done) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
