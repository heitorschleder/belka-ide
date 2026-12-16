#pragma once

#include "review/reviewsession.h"

#include <QDialog>
#include <QList>

#include <memory>

namespace belka::review {

struct AgentChoice {
    QString paneId;
    QString name;
    QString cwd;
    bool blocked = false;
};

class SendReviewDialog : public QDialog {
    Q_OBJECT

public:
    enum class Destination { Agent, PullRequest };

    SendReviewDialog(const ReviewSession& session, const QString& paneId, const QString& agentName,
                     bool agentBlocked, QWidget* parent = nullptr);
    SendReviewDialog(const ReviewSession& session, const QString& reviewKey, const QList<AgentChoice>& agents,
                     const QString& worktree, QWidget* parent = nullptr);
    ~SendReviewDialog() override;

    Destination destination() const;
    void setDestination(Destination destination);
    int pullRequestNumber() const;
    void setPullRequestNumber(int number);
    QString selectedAgentPaneId() const;
    QString agentPromptText() const;
    QString previewText() const;
    bool canSend() const;

    static int preselectedAgentIndex(const QList<AgentChoice>& agents, const QString& worktree);
    static bool isInside(const QString& path, const QString& directory);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
