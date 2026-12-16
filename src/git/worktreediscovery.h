#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace belka::git {

struct DiscoveredWorktree {
    QString path;
    QString repoName;
    QString branch;
    QDateTime lastChange;
};

QList<DiscoveredWorktree> discoverWorktrees(const QString& spaceCwd, const QStringList& patterns,
                                            const QStringList& agentCwds);

}
