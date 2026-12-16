#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <optional>

namespace belka::protocol {
struct Note;
struct Activity;
}

namespace belka::mcp {

class BoardClient;

class McpServer {
public:
    McpServer(BoardClient* board, QString version);

    std::optional<QJsonObject> handleLine(const QByteArray& line);

private:
    struct Actors;

    BoardClient* m_board;
    QString m_version;

    QJsonObject initialize(const QJsonValue& id, const QJsonObject& params) const;
    QJsonObject toolsList(const QJsonValue& id) const;
    QJsonObject callTool(const QJsonValue& id, const QJsonObject& params);
    void dispatchTool(const QString& name, const QJsonObject& args, const Actors& actors, QString* text, bool* isError) const;
    void listNotes(const QString& board, const QJsonObject& args, const Actors& actors, QString* text, bool* isError) const;
    void addNote(const QString& board, const QJsonObject& args, const Actors& actors, QString* text, bool* isError) const;
    void updateNote(const QJsonObject& args, const Actors& actors, QString* text, bool* isError) const;
    void doneNote(const QJsonObject& args, QString* text, bool* isError) const;
    void assignToMe(const QJsonObject& args, const Actors& actors, QString* text, bool* isError) const;
    void listActivities(QString* text, bool* isError) const;
    void addActivity(const QJsonObject& args, QString* text, bool* isError) const;
    void startActivity(const QJsonObject& args, QString* text, bool* isError) const;
    void doneActivity(const QJsonObject& args, QString* text, bool* isError) const;
    QString noteLine(const protocol::Note& note, const Actors& actors) const;
    QString activityLine(const protocol::Activity& activity) const;
    static QString activityFailure(const QString& code, const QString& message);
    Actors actors() const;
    QString boardFor(const QJsonObject& args, QString* error) const;
    static void fail(QString* text, bool* isError, const QString& message);
};

}
