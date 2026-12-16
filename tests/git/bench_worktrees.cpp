#include "git/repository.h"
#include "git/worktreediscovery.h"
#include "git/worktreescanner.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QTextStream>

#include <sys/resource.h>

namespace {

double threadCpuMs()
{
    rusage usage{};
#ifdef RUSAGE_THREAD
    getrusage(RUSAGE_THREAD, &usage);
#else
    getrusage(RUSAGE_SELF, &usage);
#endif
    return usage.ru_utime.tv_sec * 1000.0 + usage.ru_utime.tv_usec / 1000.0
        + usage.ru_stime.tv_sec * 1000.0 + usage.ru_stime.tv_usec / 1000.0;
}

struct Sample {
    double wallMs = 0;
    double cpuMs = 0;
};

template <typename Fn>
Sample measure(Fn&& fn)
{
    QElapsedTimer wall;
    const double cpu0 = threadCpuMs();
    wall.start();
    fn();
    return {double(wall.nsecsElapsed()) / 1e6, threadCpuMs() - cpu0};
}

}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    const QStringList paths = app.arguments().mid(1);
    const int rounds = 3;

    for (const QString& path : paths) {
        const QString canonical = QFileInfo(path).canonicalFilePath();
        if (canonical.isEmpty())
            continue;
        out << "== " << canonical << "\n";

        belka::git::Repository::open(canonical);
        for (int round = 0; round < rounds; ++round) {
            QString base;
            const Sample baseSample = measure([&] { base = belka::git::defaultBaseRef(canonical); });
            std::optional<belka::git::Repository> repo = belka::git::Repository::open(canonical);
            if (!repo)
                continue;
            const QString branch = repo->currentBranch();
            const QString ref = (base.isEmpty() || base == branch) ? QStringLiteral("HEAD") : base;

            QList<belka::git::FileChange> headChanges;
            const Sample headSample = measure([&] { headChanges = repo->changes(QStringLiteral("HEAD")); });
            QList<belka::git::FileChange> baseChanges;
            const Sample baseChangesSample = measure([&] { baseChanges = repo->changes(ref); });
            const Sample scanSample = measure([&] { belka::git::scanWorktree({QStringLiteral("p"), canonical}); });
            const Sample discoverSample = measure([&] {
                belka::git::discoverWorktrees(canonical, {}, false);
            });

            out << "round " << round << " base=" << ref << " branch=" << branch
                << " changes(HEAD)=" << headChanges.size() << " " << headSample.wallMs << "ms/" << headSample.cpuMs << "cpu"
                << " changes(base)=" << baseChanges.size() << " " << baseChangesSample.wallMs << "ms/" << baseChangesSample.cpuMs << "cpu"
                << " defaultBaseRef=" << baseSample.wallMs << "ms"
                << " scanWorktree=" << scanSample.wallMs << "ms/" << scanSample.cpuMs << "cpu"
                << " discover(space=" << canonical << ")=" << discoverSample.wallMs << "ms/" << discoverSample.cpuMs << "cpu\n";
        }
    }
    out.flush();
    return 0;
}
