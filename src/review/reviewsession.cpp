#include "review/reviewsession.h"

namespace belka::review {

ReviewSession::ReviewSession(QObject* parent) : QObject(parent) {}

int ReviewSession::add(const QString&, const QString&, int, const QString&, const QString&) { return 0; }
bool ReviewSession::remove(int) { return false; }
void ReviewSession::clear(const QString&) {}
QList<ReviewComment> ReviewSession::comments(const QString&) const { return {}; }
QList<ReviewComment> ReviewSession::commentsForFile(const QString&, const QString&) const { return {}; }
int ReviewSession::count(const QString&) const { return 0; }
QString ReviewSession::agentPrompt(const QString&) const { return {}; }
QList<PullRequestComment> ReviewSession::pullRequestComments(const QString&) const { return {}; }

}
