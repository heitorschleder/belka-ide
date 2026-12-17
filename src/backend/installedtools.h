#pragma once

#include <QString>

namespace belka::backend::installed {

QString executable(const QString& name);
QString serverExecutable(const QString& bundledDir);
bool serverOutsideInstall();

}
