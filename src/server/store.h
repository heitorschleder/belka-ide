#pragma once

#include "protocol/protocol.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace belka::server {

struct StoredTerminal {
    protocol::Terminal terminal;
    QStringList command;
};

class Store {
public:
    explicit Store(const QString& dataDir);
    ~Store();

    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    bool isOpen() const;
    QString errorText() const;

    QString nextId(const QString& prefix);

    QList<protocol::Space> loadSpaces() const;
    QList<StoredTerminal> loadTerminals() const;

    bool saveSpace(const protocol::Space& space);
    bool deleteSpace(const QString& spaceId);
    bool saveTerminal(const StoredTerminal& terminal);
    bool deleteTerminal(const QString& terminalId);

    QList<protocol::Note> loadNotes(const QString& boardId) const;
    std::optional<protocol::Note> loadNote(const QString& noteId) const;
    bool saveNote(const protocol::Note& note);
    bool deleteNote(const QString& noteId);
    bool deleteNotesOfBoard(const QString& boardId);

    bool beginTransaction();
    bool commitTransaction();
    void rollbackTransaction();

    QList<protocol::Activity> loadActivities(const QString& spaceId) const;
    std::optional<protocol::Activity> loadActivity(const QString& activityId) const;
    bool saveActivity(const protocol::Activity& activity);
    bool deleteActivity(const QString& activityId);
    bool deleteActivitiesOfTerminal(const QString& terminalId);
    bool deleteActivitiesOfSpace(const QString& spaceId);

private:
    bool open(const QString& path);
    bool createSchema();
    bool addColumnIfMissing(const QString& table, const QString& column, const QString& definition);

    QString m_connectionName;
    QString m_error;
    bool m_open = false;
};

}
