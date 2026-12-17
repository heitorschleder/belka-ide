#include "backend/installedtools.h"

#include <QDir>
#include <QFileInfo>

namespace belka::backend::installed {

namespace {

bool insideAppImage()
{
    return !qEnvironmentVariable("APPIMAGE").isEmpty();
}

QString installRoot()
{
    return QDir::homePath() + QStringLiteral("/.local/opt/belka-ide");
}

}

QString executable(const QString& name)
{
    const QString path = QDir::homePath() + QStringLiteral("/.local/bin/") + name;
    const QFileInfo info(path);
    return info.isFile() && info.isExecutable() ? path : QString();
}

bool runsFromInstall(const QString& appDir)
{
    const QString root = QFileInfo(installRoot()).canonicalFilePath();
    const QString dir = QFileInfo(appDir).canonicalFilePath();
    return !root.isEmpty() && !dir.isEmpty() && dir.startsWith(root + QLatin1Char('/'));
}

QString serverExecutable(const QString& bundledDir)
{
    const QString bundled = bundledDir + QStringLiteral("/belka-server");
    if (!insideAppImage() && !runsFromInstall(bundledDir))
        return bundled;
    const QString fixed = executable(QStringLiteral("belka-server"));
    return fixed.isEmpty() ? bundled : fixed;
}

QString serverBinary(const QString& bundledDir)
{
    const QString chosen = serverExecutable(bundledDir);
    if (chosen != executable(QStringLiteral("belka-server")))
        return chosen;
    const QString real = QFileInfo(installRoot() + QStringLiteral("/current/usr/bin/belka-server")).canonicalFilePath();
    return real.isEmpty() ? chosen : real;
}

bool serverOutsideInstall()
{
    return insideAppImage() && executable(QStringLiteral("belka-server")).isEmpty();
}

}
