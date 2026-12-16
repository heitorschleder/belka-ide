#include "app/spaceconfigdialog.h"

#include <QDir>
#include <QListWidget>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using belka::app::SpaceConfigDialog;

namespace {

void makeRepository(const QString& path)
{
    QDir().mkpath(path);
    QProcess git;
    git.setWorkingDirectory(path);
    git.start(QStringLiteral("git"), {QStringLiteral("init"), QStringLiteral("-q")});
    QVERIFY(git.waitForStarted());
    QVERIFY(git.waitForFinished());
    QCOMPARE(git.exitCode(), 0);
}

}

class TstSpaceConfigDialog : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;

private slots:
    void initTestCase();
    void patternsAreTrimmedAndBlankLinesDropped();
    void previewListsWorktreesOfPatterns();
};

void TstSpaceConfigDialog::initTestCase()
{
    QVERIFY(m_dir.isValid());
}

void TstSpaceConfigDialog::patternsAreTrimmedAndBlankLinesDropped()
{
    SpaceConfigDialog dialog(m_dir.path(), {QStringLiteral(" outra/* "), QString(), QStringLiteral("x/*")}, {});
    QCOMPARE(dialog.patterns(), (QStringList {QStringLiteral("outra/*"), QStringLiteral("x/*")}));
}

void TstSpaceConfigDialog::previewListsWorktreesOfPatterns()
{
    const QString space = m_dir.path() + QStringLiteral("/preview");
    makeRepository(space + QStringLiteral("/outra/Pacote"));
    SpaceConfigDialog dialog(space, {QStringLiteral("outra/*")}, {});
    auto* preview = dialog.findChild<QListWidget*>();
    QVERIFY(preview != nullptr);
    QTRY_VERIFY(preview->count() == 1 && preview->item(0)->text().startsWith(QStringLiteral("outra / Pacote")));
}

QTEST_MAIN(TstSpaceConfigDialog)
#include "tst_spaceconfigdialog.moc"
