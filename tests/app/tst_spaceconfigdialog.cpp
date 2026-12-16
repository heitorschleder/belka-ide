#include "app/spaceconfigdialog.h"

#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QListWidget>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using belka::app::SpaceConfigDialog;

namespace {

void runGit(const QString& dir, const QStringList& args)
{
    QProcess git;
    git.setWorkingDirectory(dir);
    git.start(QStringLiteral("git"), QStringList {QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                                  QStringLiteral("-c"), QStringLiteral("user.email=test@example.com"),
                                                  QStringLiteral("-c"), QStringLiteral("commit.gpgsign=false")}
                                         + args);
    QVERIFY(git.waitForStarted());
    QVERIFY(git.waitForFinished());
    QCOMPARE(git.exitCode(), 0);
}

void makeBaseWithWorktree(const QString& base, const QString& worktree)
{
    QDir().mkpath(base);
    runGit(base, {QStringLiteral("init"), QStringLiteral("-q")});
    runGit(base, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                  QStringLiteral("-m"), QStringLiteral("init")});
    QDir().mkpath(QFileInfo(worktree).dir().absolutePath());
    runGit(base, {QStringLiteral("worktree"), QStringLiteral("add"), QStringLiteral("-q"), QStringLiteral("-b"),
                  QStringLiteral("feat"), worktree});
}

}

class TstSpaceConfigDialog : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;

private slots:
    void initTestCase();
    void patternsAreTrimmedAndBlankLinesDropped();
    void previewListsLinkedWorktreesOfPatterns();
    void mainCheckoutsAreListedOnlyWhenChecked();
};

void TstSpaceConfigDialog::initTestCase()
{
    QVERIFY(m_dir.isValid());
}

void TstSpaceConfigDialog::patternsAreTrimmedAndBlankLinesDropped()
{
    SpaceConfigDialog dialog(m_dir.path(), {QStringLiteral(" outra/* "), QString(), QStringLiteral("x/*")});
    QCOMPARE(dialog.patterns(), (QStringList {QStringLiteral("outra/*"), QStringLiteral("x/*")}));
}

void TstSpaceConfigDialog::previewListsLinkedWorktreesOfPatterns()
{
    const QString space = m_dir.path() + QStringLiteral("/preview");
    makeBaseWithWorktree(space + QStringLiteral("/Base"), space + QStringLiteral("/outra/Pacote"));
    SpaceConfigDialog dialog(space, {QStringLiteral("outra/*")});
    auto* preview = dialog.findChild<QListWidget*>();
    QVERIFY(preview != nullptr);
    QTRY_VERIFY(preview->count() == 1 && preview->item(0)->text().startsWith(QStringLiteral("outra/Pacote")));
    QVERIFY(preview->item(0)->text().contains(QStringLiteral("feat")));
}

void TstSpaceConfigDialog::mainCheckoutsAreListedOnlyWhenChecked()
{
    const QString space = m_dir.path() + QStringLiteral("/checkbox");
    makeBaseWithWorktree(space + QStringLiteral("/Base"), space + QStringLiteral("/outra/Pacote"));
    SpaceConfigDialog dialog(space, {QStringLiteral("outra/*")});
    auto* preview = dialog.findChild<QListWidget*>();
    auto* checkbox = dialog.findChild<QCheckBox*>();
    QVERIFY(preview != nullptr);
    QVERIFY(checkbox != nullptr);
    QVERIFY(!checkbox->isChecked());
    QTRY_COMPARE(preview->count(), 1);

    QDir().mkpath(space + QStringLiteral("/outra/Principal"));
    runGit(space + QStringLiteral("/outra/Principal"), {QStringLiteral("init"), QStringLiteral("-q")});
    checkbox->setChecked(true);
    QTRY_COMPARE(preview->count(), 2);
}

QTEST_MAIN(TstSpaceConfigDialog)
#include "tst_spaceconfigdialog.moc"
