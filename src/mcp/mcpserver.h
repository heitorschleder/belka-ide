#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <optional>

namespace belka::mcp {

class BoardClient;

class McpServer {
public:
    McpServer(BoardClient* board, QString version);

    std::optional<QJsonObject> handleLine(const QByteArray& line);

private:
    BoardClient* m_board;
    QString m_version;

    QJsonObject initialize(const QJsonValue& id, const QJsonObject& params) const;
    QJsonObject toolsList(const QJsonValue& id) const;
    QJsonObject callTool(const QJsonValue& id, const QJsonObject& params);
    void dispatchTool(const QString& name, const QJsonObject& args, QString* text, bool* isError) const;
    void listNotes(const QString& board, const QJsonObject& args, QString* text, bool* isError) const;
    void addNote(const QString& board, const QJsonObject& args, QString* text, bool* isError) const;
    void updateNote(const QJsonObject& args, QString* text, bool* isError) const;
    void doneNote(const QJsonObject& args, QString* text, bool* isError) const;
    void assignToMe(const QJsonObject& args, QString* text, bool* isError) const;
    QString boardFor(const QJsonObject& args, QString* error) const;
    static void fail(QString* text, bool* isError, const QString& message);
};

}
