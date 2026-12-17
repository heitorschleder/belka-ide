#include "app/mcpsetup.h"
#include "app/namedialog.h"
#include "app/newagentdialog.h"
#include "app/settingsview.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>

using namespace belka::app;

namespace {

QString belkaMcpPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/belka-mcp");
}

QPushButton* buttonWithText(QWidget* parent, const QString& text)
{
    for (QPushButton* button : parent->findChildren<QPushButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

QLabel* labelWithText(QWidget* parent, const QString& text)
{
    for (QLabel* label : parent->findChildren<QLabel*>()) {
        if (label->text() == text)
            return label;
    }
    return nullptr;
}

QString readAll(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QTextStream(&file).readAll();
}

bool writeScript(const QString& path, const QString& body)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    QTextStream(&file) << body;
    file.close();
    return QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                                           | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                           | QFileDevice::ReadOther | QFileDevice::ExeOther);
}

}

class TstMcpSetup : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void launcherUsesBelkaMcpNextToExecutable();
    void launcherUsesAppImageWhenSet();
    void launcherUsesInstalledMcpInsideAppImage();
    void claudeAddArgumentsAreExact();
    void shellQuotingProtectsSpaces();
    void snippetsCarryTheCommand();
    void hooksSnippetNamesTheServer();
    void missingMcpBinaryIsWarned();
    void configureNowRunsClaudeAddWithoutShell();
    void claudeMissingDisablesConfiguration();
    void screenshotsWhenRequested();

private:
    QString makeFakeClaude(const QString& dir);
    QString m_originalPath;
    QString m_originalAppImage;
    QString m_originalHome;
    QString m_fakeHome;
    QTemporaryDir m_dir;
};

void TstMcpSetup::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
    m_originalPath = qEnvironmentVariable("PATH");
    m_originalAppImage = qEnvironmentVariable("APPIMAGE");
    m_originalHome = qEnvironmentVariable("HOME");
}

void TstMcpSetup::init()
{
    qunsetenv("APPIMAGE");
    qputenv("PATH", m_originalPath.toUtf8());
    m_fakeHome = m_dir.path() + QStringLiteral("/home");
    QDir(m_fakeHome + QStringLiteral("/.local")).removeRecursively();
    QDir().mkpath(m_fakeHome);
    qputenv("HOME", m_fakeHome.toUtf8());
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.clear();
}

void TstMcpSetup::cleanup()
{
    qputenv("PATH", m_originalPath.toUtf8());
    qputenv("HOME", m_originalHome.toUtf8());
    if (m_originalAppImage.isEmpty())
        qunsetenv("APPIMAGE");
    else
        qputenv("APPIMAGE", m_originalAppImage.toUtf8());
}

void TstMcpSetup::launcherUsesBelkaMcpNextToExecutable()
{
    const mcp::Launcher launcher = mcp::launcher();
    QCOMPARE(launcher.program, belkaMcpPath());
    QVERIFY(launcher.args.isEmpty());
}

void TstMcpSetup::launcherUsesAppImageWhenSet()
{
    qputenv("APPIMAGE", "/opt/Belka/Belka.AppImage");
    const mcp::Launcher launcher = mcp::launcher();
    QCOMPARE(launcher.program, QStringLiteral("/opt/Belka/Belka.AppImage"));
    QCOMPARE(launcher.args, QStringList{QStringLiteral("mcp")});
}

void TstMcpSetup::launcherUsesInstalledMcpInsideAppImage()
{
    const QString bin = m_fakeHome + QStringLiteral("/.local/bin");
    QDir().mkpath(bin);
    QVERIFY(writeScript(bin + QStringLiteral("/belka-mcp"), QStringLiteral("#!/bin/sh\n")));
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    const mcp::Launcher launcher = mcp::launcher();
    QCOMPARE(launcher.program, bin + QStringLiteral("/belka-mcp"));
    QVERIFY(launcher.args.isEmpty());
}

void TstMcpSetup::claudeAddArgumentsAreExact()
{
    const mcp::Launcher plain{QStringLiteral("/opt/belka/belka-mcp"), {}};
    QCOMPARE(mcp::claudeAddArguments(plain),
             (QStringList{QStringLiteral("mcp"), QStringLiteral("add"), QStringLiteral("--scope"),
                          QStringLiteral("user"), QStringLiteral("belka"), QStringLiteral("--"),
                          QStringLiteral("/opt/belka/belka-mcp")}));

    const mcp::Launcher appImage{QStringLiteral("/opt/Belka.AppImage"), {QStringLiteral("mcp")}};
    QCOMPARE(mcp::claudeAddArguments(appImage).mid(6),
             (QStringList{QStringLiteral("/opt/Belka.AppImage"), QStringLiteral("mcp")}));
    QCOMPARE(mcp::claudeAddCommandText(plain),
             QStringLiteral("claude mcp add --scope user belka -- /opt/belka/belka-mcp"));
}

void TstMcpSetup::shellQuotingProtectsSpaces()
{
    QCOMPARE(mcp::shellQuoted(QStringLiteral("/opt/belka/belka-mcp")), QStringLiteral("/opt/belka/belka-mcp"));
    QCOMPARE(mcp::shellQuoted(QStringLiteral("/opt/Minha Pasta/belka-mcp")),
             QStringLiteral("'/opt/Minha Pasta/belka-mcp'"));
}

void TstMcpSetup::snippetsCarryTheCommand()
{
    const QString program = belkaMcpPath();
    const mcp::Launcher plain{program, {}};
    const mcp::Launcher appImage{QStringLiteral("/opt/Belka.AppImage"), {QStringLiteral("mcp")}};

    QVERIFY(mcp::claudeAddCommandText(plain).contains(QStringLiteral("claude mcp add --scope user belka -- ") + program));
    QVERIFY(mcp::claudeAddCommandText(appImage).endsWith(QStringLiteral("-- /opt/Belka.AppImage mcp")));

    QVERIFY(mcp::codexSnippet(plain).contains(QStringLiteral("[mcp_servers.belka]")));
    QVERIFY(mcp::codexSnippet(plain).contains(QStringLiteral("command = \"%1\"").arg(program)));
    QVERIFY(mcp::codexSnippet(plain).contains(QStringLiteral("args = []")));
    QVERIFY(mcp::codexSnippet(appImage).contains(QStringLiteral("command = \"/opt/Belka.AppImage\"")));
    QVERIFY(mcp::codexSnippet(appImage).contains(QStringLiteral("args = [\"mcp\"]")));

    for (const mcp::Launcher& launcher : {plain, appImage}) {
        const QJsonObject root = QJsonDocument::fromJson(mcp::geminiSnippet(launcher).toUtf8()).object();
        const QJsonObject server = root.value(QStringLiteral("mcpServers")).toObject().value(QStringLiteral("belka")).toObject();
        QCOMPARE(server.value(QStringLiteral("command")).toString(), launcher.program);
        QCOMPARE(server.value(QStringLiteral("args")).toArray().size(), launcher.args.size());
    }
}

void TstMcpSetup::hooksSnippetNamesTheServer()
{
    const QString hooks = mcp::hooksSnippet();
    QVERIFY(hooks.contains(QStringLiteral("belka-server report --status blocked")));
    QVERIFY(hooks.contains(QStringLiteral("belka-server report --status done")));
    QVERIFY(hooks.contains(QStringLiteral("belka-server report --status working")));
    QVERIFY(!QJsonDocument::fromJson(hooks.toUtf8()).isNull());
}

void TstMcpSetup::missingMcpBinaryIsWarned()
{
    SettingsView dialog(nullptr);
    QLabel* warning = labelWithText(&dialog, QStringLiteral("belka-mcp ainda não instalado"));
    QVERIFY(warning);
    QVERIFY(!warning->isHidden());
    QVERIFY(labelWithText(&dialog, QStringLiteral("MCP: %1").arg(belkaMcpPath())));
}

QString TstMcpSetup::makeFakeClaude(const QString& dir)
{
    const QString log = dir + QStringLiteral("/calls.log");
    QDir().mkpath(dir + QStringLiteral("/bin"));
    writeScript(dir + QStringLiteral("/bin/claude"),
                QStringLiteral("#!/bin/sh\necho \"$*\" >> '%1'\nexit 0\n").arg(log));
    return log;
}

void TstMcpSetup::configureNowRunsClaudeAddWithoutShell()
{
    QTemporaryDir fake;
    QVERIFY(fake.isValid());
    const QString log = makeFakeClaude(fake.path());
    qputenv("PATH", (fake.path() + QStringLiteral("/bin")).toUtf8());

    SettingsView dialog(nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(labelWithText(&dialog, QStringLiteral("Configurado")) != nullptr, 5000);

    QPushButton* configure = buttonWithText(&dialog, QStringLiteral("Configurar agora"));
    QVERIFY(configure);
    QVERIFY(configure->isEnabled());
    configure->click();

    const QString expected = QStringLiteral("mcp add --scope user belka -- %1").arg(belkaMcpPath());
    QTRY_VERIFY_WITH_TIMEOUT(readAll(log).split(QLatin1Char('\n')).contains(expected), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(labelWithText(&dialog, QStringLiteral("Configurado")) != nullptr, 5000);
}

void TstMcpSetup::claudeMissingDisablesConfiguration()
{
    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    qputenv("PATH", empty.path().toUtf8());

    SettingsView dialog(nullptr);
    QVERIFY(labelWithText(&dialog, QStringLiteral("Claude Code não encontrado")));
    QPushButton* configure = buttonWithText(&dialog, QStringLiteral("Configurar agora"));
    QVERIFY(configure);
    QVERIFY(!configure->isEnabled());
}

void TstMcpSetup::screenshotsWhenRequested()
{
    const QString dir = qEnvironmentVariable("BELKA_SCREENSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("BELKA_SCREENSHOT_DIR não definido");

    QTemporaryDir fake;
    QVERIFY(fake.isValid());
    makeFakeClaude(fake.path());
    qputenv("PATH", (fake.path() + QStringLiteral("/bin")).toUtf8());

    SettingsView dialog(nullptr);
    dialog.resize(640, 400);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QTRY_VERIFY_WITH_TIMEOUT(labelWithText(&dialog, QStringLiteral("Configurado")) != nullptr, 5000);

    QListWidget* sections = dialog.findChild<QListWidget*>();
    QVERIFY(sections);
    const QStringList names{QStringLiteral("aparencia"), QStringLiteral("servidor"), QStringLiteral("agentes-mcp")};
    for (int row = 0; row < names.size(); ++row) {
        sections->setCurrentRow(row);
        QTest::qWait(50);
        QVERIFY(dialog.grab().save(QStringLiteral("%1/75-secao-%2.png").arg(dir, names.at(row))));
    }

    NewAgentDialog agent(QStringLiteral("/home/exemplo/projeto"));
    agent.show();
    QTest::qWait(50);
    QVERIFY(agent.grab().save(QStringLiteral("%1/75-dialogo-novo-agente.png").arg(dir)));

    NameDialog rename(QStringLiteral("Renomear agente"), QStringLiteral("claude-1"));
    rename.show();
    QTest::qWait(50);
    QVERIFY(rename.grab().save(QStringLiteral("%1/75-dialogo-renomear.png").arg(dir)));
}

QTEST_MAIN(TstMcpSetup)
#include "tst_mcpsetup.moc"
