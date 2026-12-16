#pragma once

#include "backend/agentbackend.h"
#include "review/reviewsession.h"

#include <QObject>
#include <QStringList>

#include <memory>

namespace belka::review {

struct CommandLine {
    QString program;
    QStringList arguments;
};

CommandLine agentPromptCommand(const QString& paneId, const QString& prompt);
CommandLine pullRequestCommentCommand(const QString& repoSlug, int pullRequest, const QString& commitId,
                                      const PullRequestComment& comment);

class ReviewSender : public QObject {
    Q_OBJECT

public:
    explicit ReviewSender(QObject* parent = nullptr);
    ~ReviewSender() override;

    void setProgramOverride(const QString& program);
    void setBackend(backend::AgentBackend* backend);

    void sendToAgent(const QString& paneId, const QString& prompt, const QString& workingDirectory);
    void sendToPullRequest(int pullRequest, const QList<PullRequestComment>& comments, const QString& workingDirectory);

signals:
    void finished(bool ok, const QString& message);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
