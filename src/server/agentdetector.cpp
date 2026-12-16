#include "server/agentdetector.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

#include <cstring>
#include <unistd.h>

#if defined(Q_OS_MACOS)
#include <libproc.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#endif

namespace belka::server {

namespace {

constexpr int kReportWindowSeconds = 30;

QString readProcFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLocal8Bit(file.readAll());
}

QString executableNameOf(pid_t pid)
{
#if defined(Q_OS_MACOS)
    char buffer[PROC_PIDPATHINFO_MAXSIZE];
    if (proc_pidpath(pid, buffer, sizeof buffer) <= 0)
        return {};
    return QFileInfo(QString::fromLocal8Bit(buffer)).fileName();
#else
    return readProcFile(QStringLiteral("/proc/%1/comm").arg(pid)).trimmed();
#endif
}

QStringList commandLineOf(pid_t pid)
{
#if defined(Q_OS_MACOS)
    int mib[3] = {CTL_KERN, KERN_PROCARGS2, pid};
    size_t size = 0;
    if (sysctl(mib, 3, nullptr, &size, nullptr, 0) != 0 || size == 0)
        return {};
    QByteArray buffer(static_cast<qsizetype>(size), Qt::Uninitialized);
    if (sysctl(mib, 3, buffer.data(), &size, nullptr, 0) != 0)
        return {};
    buffer.resize(static_cast<qsizetype>(size));
    return commandLineFromKernArgs(buffer);
#else
    const QString raw = readProcFile(QStringLiteral("/proc/%1/cmdline").arg(pid));
    return raw.split(QLatin1Char('\0'), Qt::SkipEmptyParts);
#endif
}

int optionNumber(const QString& line)
{
    static const QRegularExpression option(QStringLiteral(R"(^\s*(?:\x{276F}\s*)?([12])\.)"));
    const QRegularExpressionMatch match = option.match(line);
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

bool hasPermissionDialog(const QStringList& lines)
{
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString& line = lines.at(i);
        if (!line.contains(QLatin1String("Do you want to")) && !line.contains(QLatin1String("Would you like to")))
            continue;
        bool sawFirstOption = false;
        for (qsizetype j = i + 1; j < lines.size(); ++j) {
            const int number = optionNumber(lines.at(j));
            if (!sawFirstOption && number == 1)
                sawFirstOption = true;
            else if (sawFirstOption && number == 2)
                return true;
        }
    }
    return false;
}

bool hasTrustDialog(const QStringList& lines)
{
    for (const QString& line : lines) {
        if (line.contains(QLatin1String("Do you trust the files in this folder?")))
            return true;
    }
    return false;
}

}

QStringList commandLineFromKernArgs(const QByteArray& buffer)
{
    const qsizetype end = buffer.size();
    if (end < static_cast<qsizetype>(sizeof(int)))
        return {};
    int argc = 0;
    std::memcpy(&argc, buffer.constData(), sizeof argc);

    qsizetype pos = sizeof argc;
    while (pos < end && buffer.at(pos) != '\0')
        ++pos;
    while (pos < end && buffer.at(pos) == '\0')
        ++pos;

    QStringList arguments;
    for (int i = 0; i < argc && pos < end; ++i) {
        const qsizetype start = pos;
        while (pos < end && buffer.at(pos) != '\0')
            ++pos;
        arguments.append(QString::fromLocal8Bit(buffer.mid(start, pos - start)));
        ++pos;
    }
    return arguments;
}

QString foregroundCwd(int ptyMasterFd)
{
    const pid_t group = tcgetpgrp(ptyMasterFd);
    if (group <= 0)
        return {};
#if defined(Q_OS_MACOS)
    proc_vnodepathinfo info {};
    if (proc_pidinfo(group, PROC_PIDVNODEPATHINFO, 0, &info, sizeof info) <= 0)
        return {};
    return QString::fromLocal8Bit(info.pvi_cdir.vip_path);
#else
    return QFile::symLinkTarget(QStringLiteral("/proc/%1/cwd").arg(group));
#endif
}

QString foregroundProcessName(int ptyMasterFd)
{
    const pid_t group = tcgetpgrp(ptyMasterFd);
    if (group <= 0)
        return {};

    const QString name = executableNameOf(group);
    if (name != QLatin1String("claude") && commandLineIsClaude(commandLineOf(group)))
        return QStringLiteral("claude");
    return name;
}

bool commandLineIsClaude(const QStringList& arguments)
{
    for (const QString& argument : arguments) {
        if (argument.endsWith(QLatin1String("/claude")) || argument.contains(QLatin1String("@anthropic-ai/claude-code")))
            return true;
    }
    return false;
}

QString agentForProcess(const QString& processName)
{
    static const QHash<QString, QString> agents = {
        {QStringLiteral("claude"), QStringLiteral("claude")},
    };
    return agents.value(processName);
}

protocol::Status claudeStatusFromScreen(const QStringList& screenLines, protocol::Status previous)
{
    const qsizetype first = qMax<qsizetype>(0, screenLines.size() - 15);
    const QStringList tail = screenLines.mid(first);

    if (hasPermissionDialog(tail) || hasTrustDialog(tail))
        return protocol::Status::Blocked;

    for (const QString& line : tail) {
        if (line.contains(QLatin1String("esc to interrupt")))
            return protocol::Status::Working;
    }

    if (previous == protocol::Status::Working || previous == protocol::Status::Blocked || previous == protocol::Status::Done)
        return protocol::Status::Done;
    return protocol::Status::Idle;
}

AgentTracker::Update AgentTracker::observe(const QString& processName, const QStringList& screenLines, const QDateTime& now)
{
    m_agent = agentForProcess(processName);
    if (m_agent.isEmpty()) {
        m_status = protocol::Status::Unknown;
        m_reported = protocol::Status::Unknown;
        return {};
    }

    const bool reportIsFresh = m_reported != protocol::Status::Unknown && m_reportedAt.secsTo(now) < kReportWindowSeconds;
    if (reportIsFresh)
        m_status = m_reported;
    else
        m_status = claudeStatusFromScreen(screenLines, m_status);

    return {m_agent, m_status};
}

void AgentTracker::report(protocol::Status status, const QDateTime& now)
{
    m_reported = status;
    m_reportedAt = now;
    m_status = status;
}

void AgentTracker::markSeen()
{
    if (m_status == protocol::Status::Done)
        m_status = protocol::Status::Idle;
    if (m_reported == protocol::Status::Done)
        m_reported = protocol::Status::Unknown;
}

}
