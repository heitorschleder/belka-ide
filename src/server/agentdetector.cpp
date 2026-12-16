#include "server/agentdetector.h"

namespace belka::server {

QString foregroundProcessName(int) { return {}; }
QString agentForProcess(const QString&) { return {}; }
protocol::Status claudeStatusFromScreen(const QStringList&, protocol::Status previous) { return previous; }

AgentTracker::Update AgentTracker::observe(const QString&, const QStringList&, const QDateTime&)
{
    return {m_agent, m_status};
}

void AgentTracker::report(protocol::Status status, const QDateTime& now)
{
    m_reported = status;
    m_reportedAt = now;
}

void AgentTracker::markSeen() {}

}
