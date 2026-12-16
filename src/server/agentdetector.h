#pragma once

#include "protocol/protocol.h"

#include <QDateTime>
#include <QString>
#include <QStringList>

namespace belka::server {

QString foregroundProcessName(int ptyMasterFd);
QString agentForProcess(const QString& processName);
protocol::Status claudeStatusFromScreen(const QStringList& screenLines, protocol::Status previous);

class AgentTracker {
public:
    struct Update {
        QString agent;
        protocol::Status status = protocol::Status::Unknown;
    };

    Update observe(const QString& processName, const QStringList& screenLines, const QDateTime& now);
    void report(protocol::Status status, const QDateTime& now);
    void markSeen();

    QString agent() const { return m_agent; }
    protocol::Status status() const { return m_status; }

private:
    QString m_agent;
    protocol::Status m_status = protocol::Status::Unknown;
    QDateTime m_reportedAt;
    protocol::Status m_reported = protocol::Status::Unknown;
};

}
