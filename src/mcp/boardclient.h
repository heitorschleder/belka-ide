#pragma once

#include <QJsonObject>
#include <QLocalSocket>
#include <QString>

namespace belka::mcp {

class BoardClient {
public:
    struct Reply {
        bool ok = false;
        QJsonObject result;
        QString errorCode;
        QString errorMessage;
    };

    BoardClient(QString socketPath, QString token);

    bool identify(QString* error);
    bool identified() const;
    QString spaceId() const;
    QString terminalId() const;

    Reply request(const QString& method, const QJsonObject& params);

private:
    QString m_socketPath;
    QString m_token;
    QLocalSocket m_socket;
    QByteArray m_buffer;
    qint64 m_nextId = 1;
    QString m_spaceId;
    QString m_terminalId;
    bool m_identified = false;

    bool readLine(QByteArray* line);
};

}
