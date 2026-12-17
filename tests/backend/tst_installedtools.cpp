#include "backend/installedtools.h"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace belka::backend;

class TstInstalledTools : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void outsideAppImageUsesBundledServer();
    void insideAppImageWithoutInstallUsesBundledServer();
    void insideAppImageUsesInstalledServer();
    void nonExecutableInstallIsIgnored();
    void serverOutsideInstallOnlyInsideAppImage();
    void runningFromInstallUsesInstalledServer();
    void serverBinaryResolvesInstalledWrapper();
    void serverBinaryKeepsBundledPath();

private:
    void installExecutable(const QString& name);
    QString m_originalHome;
    QString m_originalAppImage;
    QString m_home;
    QTemporaryDir m_dir;
};

void TstInstalledTools::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_originalHome = qEnvironmentVariable("HOME");
    m_originalAppImage = qEnvironmentVariable("APPIMAGE");
}

void TstInstalledTools::init()
{
    m_home = m_dir.path() + QStringLiteral("/home");
    QDir(m_home + QStringLiteral("/.local")).removeRecursively();
    QDir().mkpath(m_home);
    qputenv("HOME", m_home.toUtf8());
    qunsetenv("APPIMAGE");
}

void TstInstalledTools::cleanup()
{
    qputenv("HOME", m_originalHome.toUtf8());
    if (m_originalAppImage.isEmpty())
        qunsetenv("APPIMAGE");
    else
        qputenv("APPIMAGE", m_originalAppImage.toUtf8());
}

void TstInstalledTools::installExecutable(const QString& name)
{
    const QString bin = m_home + QStringLiteral("/.local/bin");
    QDir().mkpath(bin);
    QFile file(bin + QLatin1Char('/') + name);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("#!/bin/sh\n");
    file.close();
    QVERIFY(file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
}

void TstInstalledTools::outsideAppImageUsesBundledServer()
{
    installExecutable(QStringLiteral("belka-server"));
    QCOMPARE(installed::serverExecutable(QStringLiteral("/opt/belka")), QStringLiteral("/opt/belka/belka-server"));
    QVERIFY(!installed::serverOutsideInstall());
}

void TstInstalledTools::insideAppImageWithoutInstallUsesBundledServer()
{
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    QCOMPARE(installed::serverExecutable(QStringLiteral("/tmp/.mount_x/usr/bin")),
             QStringLiteral("/tmp/.mount_x/usr/bin/belka-server"));
    QVERIFY(installed::serverOutsideInstall());
}

void TstInstalledTools::insideAppImageUsesInstalledServer()
{
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    installExecutable(QStringLiteral("belka-server"));
    const QString expected = m_home + QStringLiteral("/.local/bin/belka-server");
    QCOMPARE(installed::serverExecutable(QStringLiteral("/tmp/.mount_x/usr/bin")), expected);
    QCOMPARE(installed::executable(QStringLiteral("belka-server")), expected);
    QVERIFY(!installed::serverOutsideInstall());
}

void TstInstalledTools::nonExecutableInstallIsIgnored()
{
    const QString bin = m_home + QStringLiteral("/.local/bin");
    QDir().mkpath(bin);
    QFile file(bin + QStringLiteral("/belka-server"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("data\n");
    file.close();
    QVERIFY(file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    QCOMPARE(installed::executable(QStringLiteral("belka-server")), QString());
    QCOMPARE(installed::serverExecutable(QStringLiteral("/tmp/.mount_x/usr/bin")),
             QStringLiteral("/tmp/.mount_x/usr/bin/belka-server"));
}

void TstInstalledTools::serverOutsideInstallOnlyInsideAppImage()
{
    QVERIFY(!installed::serverOutsideInstall());
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    QVERIFY(installed::serverOutsideInstall());
}

void TstInstalledTools::runningFromInstallUsesInstalledServer()
{
    const QString versionBin = m_home + QStringLiteral("/.local/opt/belka-ide/v1/usr/bin");
    QVERIFY(QDir().mkpath(versionBin));
    installExecutable(QStringLiteral("belka-server"));
    QVERIFY(installed::runsFromInstall(versionBin));
    QVERIFY(!installed::runsFromInstall(m_home + QStringLiteral("/.local/opt")));
    QVERIFY(!installed::runsFromInstall(QStringLiteral("/opt/belka")));
    QCOMPARE(installed::serverExecutable(versionBin), m_home + QStringLiteral("/.local/bin/belka-server"));
    QVERIFY(!installed::serverOutsideInstall());
}

void TstInstalledTools::serverBinaryResolvesInstalledWrapper()
{
    const QString root = m_home + QStringLiteral("/.local/opt/belka-ide");
    const QString versionBin = root + QStringLiteral("/v1/usr/bin");
    QVERIFY(QDir().mkpath(versionBin));
    QFile binary(versionBin + QStringLiteral("/belka-server"));
    QVERIFY(binary.open(QIODevice::WriteOnly));
    binary.close();
    QVERIFY(QFile::link(root + QStringLiteral("/v1"), root + QStringLiteral("/current")));
    installExecutable(QStringLiteral("belka-server"));
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    QCOMPARE(installed::serverBinary(QStringLiteral("/tmp/.mount_x/usr/bin")),
             QFileInfo(versionBin + QStringLiteral("/belka-server")).canonicalFilePath());
}

void TstInstalledTools::serverBinaryKeepsBundledPath()
{
    QCOMPARE(installed::serverBinary(QStringLiteral("/opt/belka")), QStringLiteral("/opt/belka/belka-server"));
    qputenv("APPIMAGE", "/tmp/.mount_x/Belka_IDE.AppImage");
    QCOMPARE(installed::serverBinary(QStringLiteral("/tmp/.mount_x/usr/bin")),
             QStringLiteral("/tmp/.mount_x/usr/bin/belka-server"));
}

QTEST_GUILESS_MAIN(TstInstalledTools)
#include "tst_installedtools.moc"
