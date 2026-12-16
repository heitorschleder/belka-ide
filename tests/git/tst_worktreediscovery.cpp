#include "git/worktreediscovery.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using belka::git::DiscoveredWorktree;
using belka::git::discoverWorktrees;

namespace {

void runCommand(const QString& program, const QString& dir, const QStringList& args)
{
    QProcess process;
    process.setWorkingDirectory(dir);
    process.start(program, args);
    QVERIFY(process.waitForStarted());
    QVERIFY(process.waitForFinished());
    QVERIFY2(process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0,
             process.readAllStandardError().constData());
}

void runGit(const QString& dir, const QStringList& args)
{
    runCommand(QStringLiteral("git"), dir,
               QStringList {QStringLiteral("-c"), QStringLiteral("user.name=Test"), QStringLiteral("-c"),
                            QStringLiteral("user.email=test@example.com"), QStringLiteral("-c"),
                            QStringLiteral("commit.gpgsign=false")}
                   + args);
}

void makeRepository(const QString& path)
{
    QDir().mkpath(path);
    runGit(path, {QStringLiteral("init"), QStringLiteral("-q")});
    QFile file(path + QStringLiteral("/README.md"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("demo\n");
    file.close();
    runGit(path, {QStringLiteral("add"), QStringLiteral("-A")});
    runGit(path, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("init")});
}

QStringList names(const QList<DiscoveredWorktree>& worktrees)
{
    QStringList result;
    for (const DiscoveredWorktree& worktree : worktrees)
        result.append(worktree.repoName);
    return result;
}

}

class TstWorktreeDiscovery : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_space;

private slots:
    void initTestCase();
    void findsWorktreeFoldersByDefault();
    void customPatternsReplaceDefaults();
    void sortsByLastChangeNewestFirst();
    void findsWorktreesListedByGit();
    void ignoresFoldersThatAreNotRepositories();
};

void TstWorktreeDiscovery::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_space = m_dir.path() + QStringLiteral("/harness");
    QDir().mkpath(m_space);
}

void TstWorktreeDiscovery::findsWorktreeFoldersByDefault()
{
    const QString space = m_space + QStringLiteral("/default");
    makeRepository(space + QStringLiteral("/.worktrees/t1/RepoA"));
    makeRepository(space + QStringLiteral("/.worktrees/t2/RepoB"));

    const QList<DiscoveredWorktree> found = discoverWorktrees(space, {}, {});
    QCOMPARE(found.size(), 2);
    QVERIFY(names(found).contains(QStringLiteral("RepoA")));
    QVERIFY(names(found).contains(QStringLiteral("RepoB")));
    QCOMPARE(found.first().branch, QStringLiteral("master"));
}

void TstWorktreeDiscovery::customPatternsReplaceDefaults()
{
    const QString space = m_space + QStringLiteral("/custom");
    makeRepository(space + QStringLiteral("/.worktrees/t1/RepoA"));
    makeRepository(space + QStringLiteral("/outra/X"));
    makeRepository(space + QStringLiteral("/outra/Y"));

    const QList<DiscoveredWorktree> found = discoverWorktrees(space, {QStringLiteral("outra/*")}, {});
    QCOMPARE(found.size(), 2);
    QVERIFY(names(found).contains(QStringLiteral("X")));
    QVERIFY(names(found).contains(QStringLiteral("Y")));
    QVERIFY(!names(found).contains(QStringLiteral("RepoA")));
}

void TstWorktreeDiscovery::sortsByLastChangeNewestFirst()
{
    const QString space = m_space + QStringLiteral("/order");
    const QString repoA = space + QStringLiteral("/.worktrees/t1/RepoA");
    const QString repoB = space + QStringLiteral("/.worktrees/t2/RepoB");
    makeRepository(repoA);
    makeRepository(repoB);
    runCommand(QStringLiteral("touch"), repoA, {QStringLiteral("-d"), QStringLiteral("2020-01-01"),
                                                QStringLiteral(".git/HEAD")});
    runCommand(QStringLiteral("touch"), repoB, {QStringLiteral("-d"), QStringLiteral("2021-01-01"),
                                                QStringLiteral(".git/HEAD")});
    QFile dirty(repoA + QStringLiteral("/notes.txt"));
    QVERIFY(dirty.open(QIODevice::WriteOnly));
    dirty.write("alteracao\n");
    dirty.close();

    const QList<DiscoveredWorktree> found = discoverWorktrees(space, {}, {});
    QCOMPARE(found.size(), 2);
    QCOMPARE(found.first().repoName, QStringLiteral("RepoA"));
    QCOMPARE(found.last().repoName, QStringLiteral("RepoB"));
    QVERIFY(found.first().lastChange > found.last().lastChange);
}

void TstWorktreeDiscovery::findsWorktreesListedByGit()
{
    const QString space = m_space + QStringLiteral("/gitlist");
    QDir().mkpath(space);
    const QString base = m_space + QStringLiteral("/gitlist-base/RepoW");
    makeRepository(base);
    runGit(base, {QStringLiteral("worktree"), QStringLiteral("add"), QStringLiteral("-q"), QStringLiteral("-b"),
                  QStringLiteral("feat"), space + QStringLiteral("/.worktrees/t3/RepoW")});

    const QList<DiscoveredWorktree> found = discoverWorktrees(space, {}, {base});
    QVERIFY(names(found).contains(QStringLiteral("RepoW")));
    bool onFeature = false;
    for (const DiscoveredWorktree& worktree : found) {
        if (worktree.path.endsWith(QStringLiteral("/.worktrees/t3/RepoW")) && worktree.branch == QStringLiteral("feat"))
            onFeature = true;
    }
    QVERIFY(onFeature);
}

void TstWorktreeDiscovery::ignoresFoldersThatAreNotRepositories()
{
    const QString space = m_space + QStringLiteral("/plain");
    QDir().mkpath(space + QStringLiteral("/.worktrees/t1/NotRepo"));

    QVERIFY(discoverWorktrees(space, {}, {}).isEmpty());
    QVERIFY(discoverWorktrees(space, {QStringLiteral(".worktrees/*/*")}, {}).isEmpty());
}

QTEST_GUILESS_MAIN(TstWorktreeDiscovery)
#include "tst_worktreediscovery.moc"
