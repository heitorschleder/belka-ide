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
    int changedFiles = 0;
};

QList<DiscoveredWorktree> discoverWorktrees(const QString& spaceCwd, const QStringList& patterns,
                                            bool includeMainCheckouts = false);

}
