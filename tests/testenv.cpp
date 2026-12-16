#include <QByteArray>
#include <QDir>
#include <QtGlobal>

#include <unistd.h>

static void isolateUserConfig()
{
    const QByteArray dir = QDir::tempPath().toUtf8() + "/belka-test-config-" + QByteArray::number(getpid());
    qputenv("XDG_CONFIG_HOME", dir);
}
Q_CONSTRUCTOR_FUNCTION(isolateUserConfig)
