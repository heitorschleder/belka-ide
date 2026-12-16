#include "backend/herdrbackend.h"

#include <QFile>
#include <QFileDevice>
#include <QTemporaryDir>
#include <QTest>

using namespace belka::backend;

namespace {

QString writeScript(const QTemporaryDir& dir, const QString& name, const QString& body)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    file.open(QIODevice::WriteOnly | QIODevice::Text);
    file.write((QStringLiteral("#!/bin/sh\n") + body + QLatin1Char('\n')).toUtf8());
    file.close();
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return path;
}

}

class TstHerdrBackend : public QObject {
    Q_OBJECT

private slots:
    void renameSpaceArgsUseWorkspaceRename();
    void renameAgentArgsUseAgentRename();
    void closeSpaceArgsUseWorkspaceClose();
    void createSpaceArgsUseLabelCwdAndNoFocus();
    void tabCreateArgsUseNoFocusAndLabel();
    void agentStartArgsPointAtPane();
    void promptArgsUseAgentPrompt();
    void paneIdFromTabCreateOutput();
    void paneIdFromTabCreateRejectsOtherOutput();
    void nameIsHerdr();
    void attachCommandUsesProgramAndPane();
    void promptSucceeds();
    void promptReportsBlockedAgent();
    void createTerminalWithoutKindOnlyCreatesTab();
    void createTerminalReportsMissingPaneId();
    void renameSpaceReportsFailure();
};

void TstHerdrBackend::renameSpaceArgsUseWorkspaceRename()
{
    QCOMPARE(renameSpaceArgs(QStringLiteral("w13"), QStringLiteral("Backend")),
             QStringList({QStringLiteral("workspace"), QStringLiteral("rename"), QStringLiteral("w13"),
                          QStringLiteral("Backend")}));
}

void TstHerdrBackend::renameAgentArgsUseAgentRename()
{
    QCOMPARE(renameAgentArgs(QStringLiteral("w13:p2"), QStringLiteral("Revisor")),
             QStringList({QStringLiteral("agent"), QStringLiteral("rename"), QStringLiteral("w13:p2"),
                          QStringLiteral("Revisor")}));
}

void TstHerdrBackend::closeSpaceArgsUseWorkspaceClose()
{
    QCOMPARE(closeSpaceArgs(QStringLiteral("w13")),
             QStringList({QStringLiteral("workspace"), QStringLiteral("close"), QStringLiteral("w13")}));
}

void TstHerdrBackend::createSpaceArgsUseLabelCwdAndNoFocus()
{
    QCOMPARE(createSpaceArgs(QStringLiteral("Backend"), QStringLiteral("/work/app")),
             QStringList({QStringLiteral("workspace"), QStringLiteral("create"), QStringLiteral("--label"),
                          QStringLiteral("Backend"), QStringLiteral("--cwd"), QStringLiteral("/work/app"),
                          QStringLiteral("--no-focus")}));
}

void TstHerdrBackend::tabCreateArgsUseNoFocusAndLabel()
{
    const QStringList args = tabCreateArgs(QStringLiteral("w13"), QStringLiteral("/work/app"), QStringLiteral("Revisão"));
    QCOMPARE(args, (QStringList{QStringLiteral("tab"), QStringLiteral("create"), QStringLiteral("--workspace"),
                                QStringLiteral("w13"), QStringLiteral("--cwd"), QStringLiteral("/work/app"),
                                QStringLiteral("--label"), QStringLiteral("Revisão"), QStringLiteral("--no-focus")}));
}

void TstHerdrBackend::agentStartArgsPointAtPane()
{
    const QStringList args = agentStartArgs(QStringLiteral("Ana"), QStringLiteral("codex"), QStringLiteral("w13-2"));
    QCOMPARE(args, (QStringList{QStringLiteral("agent"), QStringLiteral("start"), QStringLiteral("Ana"),
                                QStringLiteral("--kind"), QStringLiteral("codex"), QStringLiteral("--pane"),
                                QStringLiteral("w13-2")}));
}

void TstHerdrBackend::promptArgsUseAgentPrompt()
{
    QCOMPARE(promptArgs(QStringLiteral("w13:p2"), QStringLiteral("ajuste isso")),
             QStringList({QStringLiteral("agent"), QStringLiteral("prompt"), QStringLiteral("w13:p2"),
                          QStringLiteral("ajuste isso")}));
}

void TstHerdrBackend::paneIdFromTabCreateOutput()
{
    const QByteArray output =
        R"({"type":"tab_created","tab":{"tab_id":"w13:t3","workspace_id":"w13","number":3,"label":"Ana",)"
        R"("focused":false,"pane_count":1,"agent_status":"unknown"},"root_pane":{"pane_id":"w13:p7","tab_id":"w13:t3"}})";
    QCOMPARE(paneIdFromTabCreate(output), QStringLiteral("w13:p7"));
}

void TstHerdrBackend::paneIdFromTabCreateRejectsOtherOutput()
{
    QVERIFY(paneIdFromTabCreate("").isEmpty());
    QVERIFY(paneIdFromTabCreate("aba criada").isEmpty());
    QVERIFY(paneIdFromTabCreate(R"({"type":"tab_created","tab":{}})").isEmpty());
}

void TstHerdrBackend::nameIsHerdr()
{
    HerdrBackend backend;
    QCOMPARE(backend.name(), QStringLiteral("herdr"));
}

void TstHerdrBackend::attachCommandUsesProgramAndPane()
{
    HerdrBackend backend;
    QCOMPARE(backend.attachCommand(QStringLiteral("w1:p2")),
             QStringList({QStringLiteral("herdr"), QStringLiteral("agent"), QStringLiteral("attach"),
                          QStringLiteral("w1:p2")}));
}

void TstHerdrBackend::promptSucceeds()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HerdrBackend backend;
    backend.setProgramOverride(writeScript(dir, QStringLiteral("herdr-ok"), QStringLiteral("exit 0")));

    bool called = false;
    bool ok = false;
    QString error;
    backend.prompt(QStringLiteral("w1:p1"), QStringLiteral("prompt"),
                   [&](bool result, const QString&, const QString& message) {
                       called = true;
                       ok = result;
                       error = message;
                   });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(ok);
    QVERIFY(error.isEmpty());
}

void TstHerdrBackend::promptReportsBlockedAgent()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HerdrBackend backend;
    backend.setProgramOverride(writeScript(dir, QStringLiteral("herdr-blocked"),
                                           QStringLiteral("echo 'agent_blocked' >&2\nexit 1")));

    bool called = false;
    bool ok = true;
    QString error;
    backend.prompt(QStringLiteral("w1:p1"), QStringLiteral("prompt"),
                   [&](bool result, const QString&, const QString& message) {
                       called = true;
                       ok = result;
                       error = message;
                   });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(!ok);
    QVERIFY(error.contains(QStringLiteral("aguardando permissão")));
}

void TstHerdrBackend::createTerminalWithoutKindOnlyCreatesTab()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HerdrBackend backend;
    backend.setProgramOverride(writeScript(
        dir, QStringLiteral("herdr-tab"),
        QStringLiteral("case \"$1\" in tab) echo '{\"root_pane\":{\"pane_id\":\"w1:p9\"}}' ;; esac\nexit 0")));

    bool called = false;
    bool ok = false;
    QString paneId;
    backend.createTerminal(QStringLiteral("w1"), QStringLiteral("Ana"), dir.path(), QString(),
                           [&](bool result, const QString& id, const QString&) {
                               called = true;
                               ok = result;
                               paneId = id;
                           });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(ok);
    QCOMPARE(paneId, QStringLiteral("w1:p9"));
}

void TstHerdrBackend::createTerminalReportsMissingPaneId()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HerdrBackend backend;
    backend.setProgramOverride(writeScript(dir, QStringLiteral("herdr-empty"), QStringLiteral("echo '{}'\nexit 0")));

    bool called = false;
    bool ok = true;
    QString error;
    backend.createTerminal(QStringLiteral("w1"), QStringLiteral("Ana"), dir.path(), QStringLiteral("claude"),
                           [&](bool result, const QString&, const QString& message) {
                               called = true;
                               ok = result;
                               error = message;
                           });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("saída inesperada do herdr"));
}

void TstHerdrBackend::renameSpaceReportsFailure()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    HerdrBackend backend;
    backend.setProgramOverride(writeScript(dir, QStringLiteral("herdr-fail"),
                                           QStringLiteral("echo 'workspace not found' >&2\nexit 1")));

    bool called = false;
    bool ok = true;
    QString error;
    backend.renameSpace(QStringLiteral("w9"), QStringLiteral("Novo"),
                        [&](bool result, const QString&, const QString& message) {
                            called = true;
                            ok = result;
                            error = message;
                        });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(!ok);
    QCOMPARE(error, QStringLiteral("workspace not found"));
}

QTEST_GUILESS_MAIN(TstHerdrBackend)
#include "tst_herdrbackend.moc"
