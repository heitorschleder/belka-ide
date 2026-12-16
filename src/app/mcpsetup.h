#pragma once

#include <QString>
#include <QStringList>

#include <functional>

namespace belka::app::mcp {

struct Launcher {
    QString program;
    QStringList args;
};

Launcher launcher();
bool isInstalled(const Launcher& launcher);
QString shellQuoted(const QString& text);
QString commandText(const Launcher& launcher);
QStringList claudeAddArguments(const Launcher& launcher);
QString claudeAddCommandText(const Launcher& launcher);
QString codexSnippet(const Launcher& launcher);
QString geminiSnippet(const Launcher& launcher);
QString hooksSnippet();

struct CommandResult {
    bool success = false;
    int exitCode = -1;
    QString output;
};

using CommandDone = std::function<void(const CommandResult&)>;

void runCommand(const QString& program, const QStringList& args, int timeoutMs, CommandDone done);

}
