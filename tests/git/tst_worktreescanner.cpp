#include "git/worktreescanner.h"

#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using belka::git::ScanRequest;
using belka::git::WorktreeInfo;
using belka::git::WorktreeScanner;
using belka::git::defaultBaseRef;
using belka::git::scanWorktree;

namespace {

void runGit(const QString& dir, const QStringList& args)
{
    QProcess git;
    git.setWorkingDirectory(dir);
    git.start(QStringLiteral("git"),
              QStringList{"-c", "user.name=Test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false"} + args);
    QVERIFY(git.waitForStarted());
    QVERIFY(git.waitForFinished());
    QVERIFY2(git.exitStatus() == QProcess::NormalExit && git.exitCode() == 0, git.readAllStandardError().constData());
}

void writeFile(const QString& path, const QByteArray& content)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(file.write(content), qint64(content.size()));
}

void commit(const QString& dir, const QString& message)
{
    runGit(dir, {"add", "-A"});
    runGit(dir, {"commit", "-m", message});
}

}

class TstWorktreeScanner : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_path;
    QString m_subdir;

private slots:
    void initTestCase();
    void scanFeatureWorktree();
    void scanFromSubfolderReturnsWorktreeRoot();
    void scanCleanMainUsesHead();
    void defaultBaseRefFallsBackToMaster();
    void nonRepositoryReportsError();
    void scannerKeepsOrderAndSharesCwd();
    void scanWhileBusyRunsPending();
};

void TstWorktreeScanner::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_path = m_dir.path();

    runGit(m_path, {"init", "-b", "main"});
    writeFile(m_path + "/a.txt", "1\n2\n3\n");
    writeFile(m_path + "/gone.txt", "x\n");
    commit(m_path, "initial");

    runGit(m_path, {"checkout", "-b", "feature"});
    writeFile(m_path + "/a.txt", "1\nTWO\n3\n");
    commit(m_path, "change a");

    writeFile(m_path + "/b.txt", "new\n");
    commit(m_path, "add b");

    QVERIFY(QFile::remove(m_path + "/gone.txt"));
    commit(m_path, "remove gone");

    writeFile(m_path + "/c.txt", "dirty\n");
    QFile a(m_path + "/a.txt");
    QVERIFY(a.open(QIODevice::Append));
    QCOMPARE(a.write("4\n"), qint64(2));
    a.close();

    m_subdir = m_path + "/sub";
    QVERIFY(QDir().mkpath(m_subdir));
}

void TstWorktreeScanner::scanFeatureWorktree()
{
    const WorktreeInfo info = scanWorktree({QStringLiteral("p1"), m_path});
    QVERIFY2(info.error.isEmpty(), qPrintable(info.error));
    QCOMPARE(info.paneId, QStringLiteral("p1"));
    QCOMPARE(info.branch, QStringLiteral("feature"));
    QCOMPARE(info.baseRef, QStringLiteral("main"));
    QCOMPARE(info.changedFiles, 4);
    QCOMPARE(QDir(info.worktree).canonicalPath(), QDir(m_path).canonicalPath());
}

void TstWorktreeScanner::scanFromSubfolderReturnsWorktreeRoot()
{
    const WorktreeInfo info = scanWorktree({QStringLiteral("p2"), m_subdir});
    QVERIFY2(info.error.isEmpty(), qPrintable(info.error));
    QCOMPARE(info.changedFiles, 4);
    QCOMPARE(QDir(info.worktree).canonicalPath(), QDir(m_path).canonicalPath());
}

void TstWorktreeScanner::scanCleanMainUsesHead()
{
    QTemporaryDir other;
    QVERIFY(other.isValid());
    runGit(other.path(), {"init", "-b", "main"});
    writeFile(other.path() + "/a.txt", "1\n");
    commit(other.path(), "initial");
    writeFile(other.path() + "/a.txt", "1\n2\n");

    const WorktreeInfo info = scanWorktree({QStringLiteral("p3"), other.path()});
    QVERIFY2(info.error.isEmpty(), qPrintable(info.error));
    QCOMPARE(info.branch, QStringLiteral("main"));
    QCOMPARE(info.baseRef, QStringLiteral("HEAD"));
    QCOMPARE(info.changedFiles, 1);
}

void TstWorktreeScanner::defaultBaseRefFallsBackToMaster()
{
    QTemporaryDir other;
    QVERIFY(other.isValid());
    runGit(other.path(), {"init", "-b", "master"});
    writeFile(other.path() + "/a.txt", "1\n");
    commit(other.path(), "initial");

    QCOMPARE(defaultBaseRef(other.path()), QStringLiteral("master"));
    QCOMPARE(defaultBaseRef(m_path), QStringLiteral("main"));
}

void TstWorktreeScanner::nonRepositoryReportsError()
{
    QTemporaryDir plain;
    QVERIFY(plain.isValid());

    const WorktreeInfo info = scanWorktree({QStringLiteral("p4"), plain.path()});
    QVERIFY(!info.error.isEmpty());
    QCOMPARE(info.changedFiles, 0);
    QVERIFY(info.worktree.isEmpty());
}

void TstWorktreeScanner::scannerKeepsOrderAndSharesCwd()
{
    WorktreeScanner scanner;
    QSignalSpy spy(&scanner, &WorktreeScanner::finished);

    scanner.scan({{QStringLiteral("p1"), m_path}, {QStringLiteral("p2"), m_path}, {QStringLiteral("p3"), m_subdir}});
    QTRY_COMPARE(spy.count(), qsizetype(1));

    const auto results = spy.at(0).at(0).value<QList<WorktreeInfo>>();
    QCOMPARE(results.size(), qsizetype(3));
    QCOMPARE(results[0].paneId, QStringLiteral("p1"));
    QCOMPARE(results[1].paneId, QStringLiteral("p2"));
    QCOMPARE(results[2].paneId, QStringLiteral("p3"));
    QCOMPARE(results[0].changedFiles, 4);
    QCOMPARE(results[1].changedFiles, 4);
    QCOMPARE(results[2].changedFiles, 4);
    QCOMPARE(QDir(results[2].worktree).canonicalPath(), QDir(m_path).canonicalPath());
}

void TstWorktreeScanner::scanWhileBusyRunsPending()
{
    WorktreeScanner scanner;
    QSignalSpy spy(&scanner, &WorktreeScanner::finished);

    scanner.scan({{QStringLiteral("first"), m_path}});
    scanner.scan({{QStringLiteral("second"), m_path}, {QStringLiteral("third"), m_subdir}});

    QTRY_COMPARE(spy.count(), qsizetype(2));
    const auto last = spy.at(1).at(0).value<QList<WorktreeInfo>>();
    QCOMPARE(last.size(), qsizetype(2));
    QCOMPARE(last[0].paneId, QStringLiteral("second"));
    QCOMPARE(last[1].paneId, QStringLiteral("third"));
    QTRY_VERIFY(!scanner.isBusy());
}

QTEST_GUILESS_MAIN(TstWorktreeScanner)
#include "tst_worktreescanner.moc"
