#include "app/gittoolview.h"
#include "diff/sidebysidediffview.h"

#include <QFile>
#include <QIODevice>
#include <QProcess>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

using belka::app::GitToolView;
using belka::app::ReviewTarget;
using belka::diff::SideBySideDiffView;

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

void waitLoaded(GitToolView& view)
{
    auto* tree = view.findChild<QTreeWidget*>(QStringLiteral("gitTree"));
    QVERIFY(tree != nullptr);
    QTRY_VERIFY(tree->topLevelItemCount() == 0 || tree->topLevelItem(0)->flags() != Qt::NoItemFlags);
}

}

class TstGitToolView : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_repo;
    QTemporaryDir m_plain;
    QString m_path;
    QString m_plainPath;

    static QPushButton* button(GitToolView& view, const char* name);

private slots:
    void initTestCase();
    void showsFirstFileOfTarget();
    void showsSideBySideDiff();
    void navigatesFilesWithoutWrapping();
    void reviewedStateSurvivesTargetSwitch();
    void unknownBaseShowsEmptyList();
    void lastTargetWinsWhenSwitchingQuickly();
};

QPushButton* TstGitToolView::button(GitToolView& view, const char* name)
{
    return view.findChild<QPushButton*>(QString::fromLatin1(name));
}

void TstGitToolView::initTestCase()
{
    QVERIFY(m_repo.isValid());
    QVERIFY(m_plain.isValid());
    m_path = m_repo.path();
    m_plainPath = m_plain.path();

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
}

void TstGitToolView::showsFirstFileOfTarget()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p1", "alpha", m_path, "main"}});
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));
    QTRY_COMPARE(view.fileCount(), 4);
    QTRY_COMPARE(view.currentFile(), QStringLiteral("a.txt"));
}

void TstGitToolView::showsSideBySideDiff()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p1", "alpha", m_path, "main"}});
    const auto* side = view.findChild<SideBySideDiffView*>();
    QVERIFY(side != nullptr);
    QTRY_VERIFY(side->chunkCount() >= 1);
}

void TstGitToolView::navigatesFilesWithoutWrapping()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p1", "alpha", m_path, "main"}});
    QPushButton* next = button(view, "nextFileButton");
    QVERIFY(next != nullptr);
    waitLoaded(view);

    next->click();
    next->click();
    next->click();
    QCOMPARE(view.currentFile(), QStringLiteral("gone.txt"));
    QVERIFY(!next->isEnabled());

    next->click();
    QCOMPARE(view.currentFile(), QStringLiteral("gone.txt"));
}

void TstGitToolView::reviewedStateSurvivesTargetSwitch()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p1", "alpha", m_path, "main"},
                     ReviewTarget{"w1:p2", "beta", m_plainPath, "main"}});
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));
    waitLoaded(view);

    view.showTarget(QStringLiteral("w1:p1"));
    waitLoaded(view);
    button(view, "nextFileButton")->click();
    button(view, "nextFileButton")->click();
    button(view, "nextFileButton")->click();
    QCOMPARE(view.currentFile(), QStringLiteral("gone.txt"));

    button(view, "markReviewedButton")->click();
    QCOMPARE(view.reviewedCount(), 1);

    view.showTarget(QStringLiteral("w1:p2"));
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p2"));
    waitLoaded(view);
    QCOMPARE(view.fileCount(), 0);
    QVERIFY(view.currentFile().isEmpty());

    view.showTarget(QStringLiteral("w1:p1"));
    waitLoaded(view);
    QCOMPARE(view.reviewedCount(), 1);
}

void TstGitToolView::unknownBaseShowsEmptyList()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p3", "gamma", m_path, "nao-existe"}});
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p3"));
    waitLoaded(view);
    QCOMPARE(view.fileCount(), 0);
    QCOMPARE(view.reviewedCount(), 0);
}

void TstGitToolView::lastTargetWinsWhenSwitchingQuickly()
{
    GitToolView view;
    view.setTargets({ReviewTarget{"w1:p1", "alpha", m_path, "main"},
                     ReviewTarget{"w1:p2", "beta", m_plainPath, "main"}});
    view.showTarget(QStringLiteral("w1:p2"));
    view.showTarget(QStringLiteral("w1:p1"));
    waitLoaded(view);
    QTest::qWait(300);
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p1"));
    QCOMPARE(view.fileCount(), 4);

    view.showTarget(QStringLiteral("w1:p1"));
    view.showTarget(QStringLiteral("w1:p2"));
    waitLoaded(view);
    QTest::qWait(300);
    QCOMPARE(view.currentPaneId(), QStringLiteral("w1:p2"));
    QCOMPARE(view.fileCount(), 0);
}

QTEST_MAIN(TstGitToolView)
#include "tst_gittoolview.moc"
