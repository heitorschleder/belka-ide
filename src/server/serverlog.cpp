#include "server/serverlog.h"

#include <QDateTime>
#include <QFile>
#include <QTextStream>

namespace belka::server {

void appendLog(const QString& logPath, const QString& message)
{
    QFile file(logPath);
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return;
    }
    QTextStream stream(&file);
    stream << QDateTime::currentDateTime().toString(Qt::ISODate) << ' ' << message << '\n';
}

}
