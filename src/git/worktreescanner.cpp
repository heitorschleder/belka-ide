#include "git/worktreescanner.h"

#include "git/repository.h"
#include "perf/perflog.h"

#include <git2.h>

#include <QFutureWatcher>
#include <QHash>
#include <QtConcurrent/QtConcurrentRun>

#include <memory>
#include <optional>
#include <utility>

namespace belka::git {

namespace {

struct RepositoryDeleter {
    void operator()(git_repository* repo) const { git_repository_free(repo); }
};
using OwnedRepository = std::unique_ptr<git_repository, RepositoryDeleter>;

struct ReferenceDeleter {
    void operator()(git_reference* ref) const { git_reference_free(ref); }
};
using OwnedReference = std::unique_ptr<git_reference, ReferenceDeleter>;

bool refExists(git_repository* repo, const char* name)
{
    git_reference* ref = nullptr;
    if (git_reference_lookup(&ref, repo, name) != 0)
        return false;
    git_reference_free(ref);
    return true;
}

QString originHeadTarget(git_repository* repo)
{
    git_reference* raw = nullptr;
    if (git_reference_lookup(&raw, repo, "refs/remotes/origin/HEAD") != 0)
        return {};
    const OwnedReference ref(raw);
    if (git_reference_type(ref.get()) != GIT_REFERENCE_SYMBOLIC)
        return {};
    return QString::fromUtf8(git_reference_symbolic_target(ref.get()));
}

QString shortRefName(const QString& ref)
{
    static const QString remotes = QStringLiteral("refs/remotes/");
    static const QString heads = QStringLiteral("refs/heads/");
    if (ref.startsWith(remotes))
        return ref.mid(remotes.size());
    if (ref.startsWith(heads))
        return ref.mid(heads.size());
    return ref;
}

bool isSameBranch(const QString& baseRef, const QString& branch)
{
    return baseRef == branch || baseRef == QStringLiteral("origin/") + branch;
}

QList<WorktreeInfo> scanAll(const QList<ScanRequest>& requests)
{
    QHash<QString, WorktreeInfo> byCwd;
    QList<WorktreeInfo> results;
    results.reserve(requests.size());
    for (const ScanRequest& request : requests) {
        const QString key = request.cwd + QLatin1Char('\n') + request.baseRef;
        if (!byCwd.contains(key))
            byCwd.insert(key, scanWorktree(request));
        WorktreeInfo info = byCwd.value(key);
        info.paneId = request.paneId;
        results.append(info);
    }
    return results;
}

}

QString defaultBaseRef(const QString& repositoryPath)
{
    if (repositoryPath.isEmpty())
        return {};

    initializeLibgit2();
    git_repository* raw = nullptr;
    if (git_repository_open_ext(&raw, repositoryPath.toUtf8().constData(), 0, nullptr) != 0)
        return {};
    const OwnedRepository repo(raw);

    const QString originHead = originHeadTarget(repo.get());
    if (!originHead.isEmpty())
        return shortRefName(originHead);
    if (refExists(repo.get(), "refs/heads/main"))
        return QStringLiteral("main");
    if (refExists(repo.get(), "refs/heads/master"))
        return QStringLiteral("master");
    if (refExists(repo.get(), "refs/remotes/origin/main"))
        return QStringLiteral("origin/main");
    if (refExists(repo.get(), "refs/remotes/origin/master"))
        return QStringLiteral("origin/master");
    return {};
}

WorktreeInfo scanWorktree(const ScanRequest& request)
{
    perf::Span span(QStringLiteral("scanWorktree"), request.cwd);
    WorktreeInfo info;
    info.paneId = request.paneId;
    if (request.cwd.isEmpty()) {
        info.error = QStringLiteral("no working directory");
        return info;
    }

    QString error;
    const auto repo = Repository::open(request.cwd, &error);
    if (!repo) {
        info.error = error;
        return info;
    }

    info.worktree = repo->workdir();
    info.branch = repo->currentBranch();
    if (request.baseRef.isEmpty()) {
        info.baseRef = defaultBaseRef(info.worktree);
        if (info.baseRef.isEmpty() || isSameBranch(info.baseRef, info.branch))
            info.baseRef = QStringLiteral("HEAD");
    } else {
        info.baseRef = request.baseRef;
    }

    const QList<FileChange> changes = repo->changes(info.baseRef, &info.error);
    info.changedFiles = int(changes.size());
    return info;
}

struct WorktreeScanner::Private {
    QFutureWatcher<QList<WorktreeInfo>> watcher;
    bool busy = false;
    std::optional<QList<ScanRequest>> pending;
};

WorktreeScanner::WorktreeScanner(QObject* parent) : QObject(parent), d(std::make_unique<Private>())
{
    qRegisterMetaType<QList<WorktreeInfo>>();
    connect(&d->watcher, &QFutureWatcher<QList<WorktreeInfo>>::finished, this, [this] {
        d->busy = false;
        const QList<WorktreeInfo> results = d->watcher.result();
        std::optional<QList<ScanRequest>> next = std::exchange(d->pending, std::nullopt);
        emit finished(results);
        if (next)
            scan(*next);
    });
}

WorktreeScanner::~WorktreeScanner()
{
    d->pending.reset();
    d->watcher.waitForFinished();
}

void WorktreeScanner::scan(const QList<ScanRequest>& requests)
{
    if (d->busy) {
        d->pending = requests;
        return;
    }
    d->busy = true;
    d->watcher.setFuture(QtConcurrent::run(scanAll, requests));
}

bool WorktreeScanner::isBusy() const
{
    return d->busy;
}

}
