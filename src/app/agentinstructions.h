#pragma once

#include <QString>

namespace belka::app::agentinstructions {

enum class BlockState { NotInstalled, Installed, Outdated };

QString instructionsText();
QString promptText();
QString activityPromptText();
QString blockText();

BlockState blockState(const QString& content);
QString installBlock(const QString& content);
QString removeBlock(const QString& content);

QString expandHome(const QString& path);
QString readFile(const QString& path);
bool writeFile(const QString& path, const QString& content, QString* error);

}
