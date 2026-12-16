#include "git/worktreediscovery.h"

#include "git/gittypes.h"
#include "git/repository.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <utility>

namespace belka::git {

namespace {

QString gitOutput(const QString& dir, const QStringList& args)
{
    QProcess git;
    git.setWorkingDirectory(dir);
    git.start(QStringLiteral("git"), args);
    if (!git.waitForStarted() || !git.waitForFinished()) {
        git.kill();
        return {};
    }
    if (git.exitStatus() != QProcess::NormalExit || git.exitCode() != 0) {
        return {};
    }
    return QString::fromUtf8(git.readAllStandardOutput());
}

bool isRepository(const QString& path)
{
    return QFileInfo::exists(path + QStringLiteral("/.git"));
}

QStringList defaultPatterns(const QString& spaceCwd)
{
    const QString name = QFileInfo(spaceCwd).fileName();
    return {QStringLiteral(".worktrees/*/*"), QStringLiteral(".worktrees/*"),
            QStringLiteral("../%1-wt/*").arg(name)};
}

QStringList expandPattern(const QString& spaceCwd, const QString& pattern)
{
    static const QRegularExpression wildcard(QStringLiteral("[*?\\[]"));
    QStringList current {spaceCwd};
    const QStringList segments = pattern.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& segment : segments) {
        QStringList next;
        for (const QString& dir : std::as_const(current)) {
            if (!segment.contains(wildcard)) {
                next.append(dir + QLatin1Char('/') + segment);
                continue;
            }
            const QRegularExpression matcher(QRegularExpression::wildcardToRegularExpression(segment));
            const QStringList entries = QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
            for (const QString& entry : entries) {
                if (matcher.match(entry).hasMatch())
                    next.append(dir + QLatin1Char('/') + entry);
            }
        }
        current = std::move(next);
    }
    for (QString& path : current)
        path = QDir::cleanPath(path);
    return current;
}

QStringList worktreesOf(const QString& repoDir)
{
    QStringList paths;
    const QString output = gitOutput(repoDir, {QStringLiteral("worktree"), QStringLiteral("list"),
                                               QStringLiteral("--porcelain")});
    for (const QString& line : output.split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("worktree ")))
            paths.append(line.mid(QStringLiteral("worktree ").size()));
    }
    return paths;
}

QStringList repositoryRoots(const QString& spaceCwd, const QStringList& agentCwds)
{
    QStringList roots;
    if (isRepository(spaceCwd))
        roots.append(spaceCwd);
    const QStringList children = QDir(spaceCwd).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& child : children) {
        const QString path = spaceCwd + QLatin1Char('/') + child;
        if (isRepository(path))
            roots.append(path);
    }
    for (const QString& cwd : agentCwds) {
        if (!cwd.isEmpty() && QFileInfo(cwd).isDir())
            roots.append(cwd);
    }
    return roots;
}

QDateTime lastChange(const QString& path, const Repository& repo)
{
    QDateTime latest;
    const auto consider = [&latest](const QString& file) {
        const QFileInfo info(file);
        if (info.exists() && (!latest.isValid() || info.lastModified() > latest))
            latest = info.lastModified();
    };
    const QStringList gitFiles = gitOutput(path, {QStringLiteral("rev-parse"), QStringLiteral("--git-path"),
                                                  QStringLiteral("HEAD"), QStringLiteral("--git-path"),
                                                  QStringLiteral("index")})
                                     .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& file : gitFiles)
        consider(QDir(path).absoluteFilePath(file));
    for (const FileChange& change : repo.changes(QStringLiteral("HEAD")))
        consider(path + QLatin1Char('/') + change.path);
    return latest;
}

DiscoveredWorktree describe(const QString& path)
{
    DiscoveredWorktree worktree;
    worktree.path = path;
    worktree.repoName = QFileInfo(path).fileName();
    if (const auto repo = Repository::open(path)) {
        worktree.branch = repo->currentBranch();
        worktree.lastChange = lastChange(path, *repo);
    }
    return worktree;
}

}

QList<DiscoveredWorktree> discoverWorktrees(const QString& spaceCwd, const QStringList& patterns,
                                            const QStringList& agentCwds)
{
    QStringList candidates;
    for (const QString& pattern : patterns.isEmpty() ? defaultPatterns(spaceCwd) : patterns)
        candidates.append(expandPattern(spaceCwd, pattern));
    if (patterns.isEmpty()) {
        for (const QString& root : repositoryRoots(spaceCwd, agentCwds))
            candidates.append(worktreesOf(root));
    }

    QSet<QString> seen;
    QList<DiscoveredWorktree> found;
    for (const QString& candidate : candidates) {
        if (!isRepository(candidate))
            continue;
        const QString canonical = QFileInfo(candidate).canonicalFilePath();
        if (canonical.isEmpty() || seen.contains(canonical))
            continue;
        seen.insert(canonical);
        found.append(describe(canonical));
    }
    std::stable_sort(found.begin(), found.end(), [](const DiscoveredWorktree& a, const DiscoveredWorktree& b) {
        return a.lastChange > b.lastChange;
    });
    return found;
}

}
