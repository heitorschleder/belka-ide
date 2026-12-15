#include "review/reviewsender.h"

namespace belka::review {

CommandLine agentPromptCommand(const QString&, const QString&) { return {}; }
CommandLine pullRequestCommentCommand(const QString&, int, const QString&, const PullRequestComment&) { return {}; }

struct ReviewSender::Private {};

ReviewSender::ReviewSender(QObject* parent) : QObject(parent), d(std::make_unique<Private>()) {}
ReviewSender::~ReviewSender() = default;

void ReviewSender::setProgramOverride(const QString&) {}
void ReviewSender::sendToAgent(const QString&, const QString&, const QString&) {}
void ReviewSender::sendToPullRequest(int, const QList<PullRequestComment>&, const QString&) {}

}
