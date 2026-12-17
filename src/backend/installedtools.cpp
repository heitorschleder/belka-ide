#include "backend/installedtools.h"

#include <QDir>
#include <QFileInfo>

namespace belka::backend::installed {

namespace {

bool insideAppImage()
{
    return !qEnvironmentVariable("APPIMAGE").isEmpty();
}

}

QString executable(const QString& name)
{
    const QString path = QDir::homePath() + QStringLiteral("/.local/bin/") + name;
    const QFileInfo info(path);
    return info.isFile() && info.isExecutable() ? path : QString();
}

QString serverExecutable(const QString& bundledDir)
{
    const QString bundled = bundledDir + QStringLiteral("/belka-server");
    if (!insideAppImage())
        return bundled;
    const QString fixed = executable(QStringLiteral("belka-server"));
    return fixed.isEmpty() ? bundled : fixed;
}

bool serverOutsideInstall()
{
    return insideAppImage() && executable(QStringLiteral("belka-server")).isEmpty();
}

}
