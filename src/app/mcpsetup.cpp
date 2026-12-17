#include "app/mcpsetup.h"

#include "backend/installedtools.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>

#include <memory>

namespace belka::app::mcp {

namespace {

constexpr auto kServerName = "belka";

QString tomlString(const QString& value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

QJsonArray argsArray(const Launcher& launcher)
{
    QJsonArray args;
    for (const QString& arg : launcher.args)
        args.append(arg);
    return args;
}

QString tomlArgs(const Launcher& launcher)
{
    QStringList quoted;
    for (const QString& arg : launcher.args)
        quoted.append(tomlString(arg));
    return QStringLiteral("[%1]").arg(quoted.join(QStringLiteral(", ")));
}

}

Launcher launcher()
{
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    const QString appDir = QCoreApplication::applicationDirPath();
    if (!appImage.isEmpty() || backend::installed::runsFromInstall(appDir)) {
        const QString fixed = backend::installed::executable(QStringLiteral("belka-mcp"));
        if (!fixed.isEmpty())
            return {fixed, {}};
    }
    if (!appImage.isEmpty())
        return {appImage, {QStringLiteral("mcp")}};
    return {appDir + QStringLiteral("/belka-mcp"), {}};
}

bool isInstalled(const Launcher& launcher)
{
    return QFileInfo::exists(launcher.program);
}

QString shellQuoted(const QString& text)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_./:=@+-]+$"));
    if (safe.match(text).hasMatch())
        return text;
    QString quoted = text;
    quoted.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QStringLiteral("'%1'").arg(quoted);
}

QString commandText(const Launcher& launcher)
{
    QStringList parts{shellQuoted(launcher.program)};
    for (const QString& arg : launcher.args)
        parts.append(shellQuoted(arg));
    return parts.join(QLatin1Char(' '));
}

QStringList claudeAddArguments(const Launcher& launcher)
{
    QStringList args{QStringLiteral("mcp"), QStringLiteral("add"), QStringLiteral("--scope"), QStringLiteral("user"),
                     QLatin1String(kServerName), QStringLiteral("--"), launcher.program};
    return args + launcher.args;
}

QString claudeAddCommandText(const Launcher& launcher)
{
    return QStringLiteral("claude mcp add --scope user %1 -- %2").arg(QLatin1String(kServerName), commandText(launcher));
}

QString codexSnippet(const Launcher& launcher)
{
    return QStringLiteral("[mcp_servers.%1]\ncommand = %2\nargs = %3\n")
        .arg(QLatin1String(kServerName), tomlString(launcher.program), tomlArgs(launcher));
}

QString geminiSnippet(const Launcher& launcher)
{
    QJsonObject server;
    server.insert(QStringLiteral("command"), launcher.program);
    server.insert(QStringLiteral("args"), argsArray(launcher));

    QJsonObject servers;
    servers.insert(QLatin1String(kServerName), server);

    QJsonObject root;
    root.insert(QStringLiteral("mcpServers"), servers);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

QString hooksSnippet()
{
    return QString::fromUtf8(R"({
  "hooks": {
    "Notification": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status blocked" } ] }
    ],
    "Stop": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status done" } ] }
    ],
    "UserPromptSubmit": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status working" } ] }
    ]
  }
}
)");
}

void runCommand(const QString& program, const QStringList& args, int timeoutMs, CommandDone done)
{
    auto* process = new QProcess;
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto settled = std::make_shared<bool>(false);

    auto settle = [process, done, settled](const CommandResult& result) {
        if (*settled)
            return;
        *settled = true;
        done(result);
        process->deleteLater();
    };

    QObject::connect(process, &QProcess::finished, process,
                     [process, settle](int exitCode, QProcess::ExitStatus status) {
                         CommandResult result;
                         result.exitCode = exitCode;
                         result.success = status == QProcess::NormalExit && exitCode == 0;
                         result.output = QString::fromLocal8Bit(process->readAll()).trimmed();
                         settle(result);
                     });
    QObject::connect(process, &QProcess::errorOccurred, process,
                     [program, settle](QProcess::ProcessError error) {
                         if (error != QProcess::FailedToStart)
                             return;
                         CommandResult result;
                         result.output = QStringLiteral("Não foi possível executar %1.").arg(program);
                         settle(result);
                     });
    QTimer::singleShot(timeoutMs, process, [process, settle] {
        CommandResult result;
        result.output = QStringLiteral("Tempo esgotado.");
        settle(result);
        process->kill();
    });

    process->start(program, args);
}

}
