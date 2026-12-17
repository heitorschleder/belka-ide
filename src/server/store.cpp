#include "server/store.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace belka::server {

namespace {

constexpr auto kSchemaVersion = "3";

bool upgradableSchemaVersion(const QString& version)
{
    return version == QLatin1String("1") || version == QLatin1String("2");
}

QString commandToJson(const QStringList& command)
{
    QJsonArray array;
    for (const QString& argument : command) {
        array.append(argument);
    }
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QString nonNull(const QString& value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

QStringList commandFromJson(const QString& json)
{
    QStringList command;
    for (const QJsonValue& value : QJsonDocument::fromJson(json.toUtf8()).array()) {
        command.append(value.toString());
    }
    return command;
}

QString patternsToJson(const QStringList& patterns)
{
    return commandToJson(patterns);
}

QStringList patternsFromJson(const QString& json)
{
    return commandFromJson(json);
}

constexpr auto kActivityColumns = "id, terminal_id, space_id, text, author, current, created_at, updated_at";

protocol::Activity activityFromQuery(const QSqlQuery& query)
{
    protocol::Activity activity;
    activity.id = query.value(0).toString();
    activity.terminalId = query.value(1).toString();
    activity.spaceId = query.value(2).toString();
    activity.text = query.value(3).toString();
    activity.author = query.value(4).toString();
    activity.current = query.value(5).toInt() != 0;
    activity.createdAt = query.value(6).toString();
    activity.updatedAt = query.value(7).toString();
    return activity;
}

constexpr auto kWorktreeColumns = "terminal_id, space_id, path, base, created_at";

protocol::AgentWorktree worktreeFromQuery(const QSqlQuery& query)
{
    protocol::AgentWorktree worktree;
    worktree.terminalId = query.value(0).toString();
    worktree.spaceId = query.value(1).toString();
    worktree.path = query.value(2).toString();
    worktree.base = query.value(3).toString();
    worktree.createdAt = query.value(4).toString();
    return worktree;
}

}

Store::Store(const QString& dataDir)
    : m_connectionName(QStringLiteral("belka-store-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    QDir().mkpath(dataDir);
    m_open = open(dataDir + QStringLiteral("/belka.db"));
}

Store::~Store()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            db.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool Store::isOpen() const
{
    return m_open;
}

QString Store::errorText() const
{
    return m_error;
}

QString Store::nextId(const QString& prefix)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) {
        return {};
    }
    const QString key = QStringLiteral("next_id.") + prefix;
    QSqlQuery read(db);
    read.prepare(QStringLiteral("SELECT value FROM meta WHERE key = ?"));
    read.addBindValue(key);
    qlonglong current = 0;
    if (read.exec() && read.next()) {
        current = read.value(0).toLongLong();
    }
    const qlonglong next = current + 1;
    QSqlQuery write(db);
    write.prepare(QStringLiteral("INSERT OR REPLACE INTO meta (key, value) VALUES (?, ?)"));
    write.addBindValue(key);
    write.addBindValue(QString::number(next));
    if (!write.exec() || !db.commit()) {
        db.rollback();
        return {};
    }
    return prefix + QString::number(next);
}

QList<protocol::Space> Store::loadSpaces() const
{
    QList<protocol::Space> spaces;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.exec(QStringLiteral("SELECT id, name, cwd, ord, worktree_patterns_json FROM spaces ORDER BY ord, id"));
    while (query.next()) {
        protocol::Space space;
        space.id = query.value(0).toString();
        space.name = query.value(1).toString();
        space.cwd = query.value(2).toString();
        space.order = query.value(3).toInt();
        space.worktreePatterns = patternsFromJson(query.value(4).toString());
        spaces.append(space);
    }
    return spaces;
}

QList<StoredTerminal> Store::loadTerminals() const
{
    QList<StoredTerminal> terminals;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.exec(QStringLiteral("SELECT id, space_id, name, cwd, command_json, agent, agent_session, ord, "
                              "can_write_general, is_manager FROM terminals ORDER BY ord, id"));
    while (query.next()) {
        StoredTerminal stored;
        stored.terminal.id = query.value(0).toString();
        stored.terminal.spaceId = query.value(1).toString();
        stored.terminal.name = query.value(2).toString();
        stored.terminal.cwd = query.value(3).toString();
        stored.terminal.alive = false;
        stored.command = commandFromJson(query.value(4).toString());
        stored.terminal.agent = query.value(5).toString();
        stored.terminal.agentSession = query.value(6).toString();
        stored.terminal.order = query.value(7).toInt();
        stored.terminal.canWriteGeneral = query.value(8).toInt() != 0;
        stored.terminal.manager = query.value(9).toInt() != 0;
        terminals.append(stored);
    }
    return terminals;
}

bool Store::saveSpace(const protocol::Space& space)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO spaces (id, name, cwd, ord, worktree_patterns_json) "
                                 "VALUES (?, ?, ?, ?, ?)"));
    query.addBindValue(space.id);
    query.addBindValue(space.name);
    query.addBindValue(space.cwd);
    query.addBindValue(space.order);
    query.addBindValue(patternsToJson(space.worktreePatterns));
    return query.exec();
}

bool Store::deleteSpace(const QString& spaceId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM terminals WHERE space_id = ?"));
    query.addBindValue(spaceId);
    if (!query.exec()) {
        return false;
    }
    query.prepare(QStringLiteral("DELETE FROM spaces WHERE id = ?"));
    query.addBindValue(spaceId);
    return query.exec();
}

bool Store::saveTerminal(const StoredTerminal& stored)
{
    const protocol::Terminal& terminal = stored.terminal;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO terminals "
                                 "(id, space_id, name, cwd, command_json, agent, agent_session, ord, can_write_general, is_manager) "
                                 "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(terminal.id);
    query.addBindValue(terminal.spaceId);
    query.addBindValue(terminal.name);
    query.addBindValue(terminal.cwd);
    query.addBindValue(commandToJson(stored.command));
    query.addBindValue(terminal.agent);
    query.addBindValue(terminal.agentSession);
    query.addBindValue(terminal.order);
    query.addBindValue(terminal.canWriteGeneral ? 1 : 0);
    query.addBindValue(terminal.manager ? 1 : 0);
    return query.exec();
}

bool Store::deleteTerminal(const QString& terminalId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM terminals WHERE id = ?"));
    query.addBindValue(terminalId);
    return query.exec();
}

QList<protocol::Note> Store::loadNotes(const QString& boardId) const
{
    return loadNotesByDoneState(boardId, false);
}

QList<protocol::Note> Store::loadDoneNotes(const QString& boardId) const
{
    return loadNotesByDoneState(boardId, true);
}

QList<protocol::Note> Store::loadNotesByDoneState(const QString& boardId, bool done) const
{
    QList<protocol::Note> notes;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT id FROM notes WHERE board_id = ? AND done_at IS %1 "
                                 "ORDER BY %2")
                      .arg(done ? QLatin1String("NOT NULL") : QLatin1String("NULL"),
                           done ? QLatin1String("done_at DESC, id") : QLatin1String("created_at, id")));
    query.addBindValue(boardId);
    if (!query.exec()) {
        return notes;
    }
    while (query.next()) {
        if (auto note = loadNote(query.value(0).toString())) {
            notes.append(*note);
        }
    }
    return notes;
}

std::optional<protocol::Note> Store::loadNote(const QString& noteId) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT id, board_id, title, body, color, tags_json, author, assignee, links_json, "
                                 "x, y, created_at, updated_at, queue_position, done_at, done_by FROM notes WHERE id = ?"));
    query.addBindValue(noteId);
    if (!query.exec() || !query.next()) {
        return std::nullopt;
    }
    protocol::Note note;
    note.id = query.value(0).toString();
    note.boardId = query.value(1).toString();
    note.title = query.value(2).toString();
    note.body = query.value(3).toString();
    note.color = query.value(4).toString();
    note.tags = patternsFromJson(query.value(5).toString());
    note.author = query.value(6).toString();
    note.assignee = query.value(7).toString();
    note.links = patternsFromJson(query.value(8).toString());
    note.x = query.value(9).toInt();
    note.y = query.value(10).toInt();
    note.createdAt = query.value(11).toString();
    note.updatedAt = query.value(12).toString();
    note.queuePosition = query.value(13).toInt();
    note.doneAt = query.value(14).toString();
    note.doneBy = query.value(15).toString();
    return note;
}

bool Store::saveNote(const protocol::Note& note)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO notes (id, board_id, title, body, color, tags_json, author, "
                                 "assignee, links_json, x, y, created_at, updated_at, queue_position, done_at, done_by) "
                                 "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(note.id);
    query.addBindValue(note.boardId);
    query.addBindValue(nonNull(note.title));
    query.addBindValue(nonNull(note.body));
    query.addBindValue(nonNull(note.color));
    query.addBindValue(patternsToJson(note.tags));
    query.addBindValue(nonNull(note.author));
    query.addBindValue(nonNull(note.assignee));
    query.addBindValue(patternsToJson(note.links));
    query.addBindValue(note.x);
    query.addBindValue(note.y);
    query.addBindValue(nonNull(note.createdAt));
    query.addBindValue(nonNull(note.updatedAt));
    query.addBindValue(note.queuePosition);
    query.addBindValue(note.doneAt.isEmpty() ? QVariant() : QVariant(note.doneAt));
    query.addBindValue(note.doneBy.isEmpty() ? QVariant() : QVariant(note.doneBy));
    return query.exec();
}

bool Store::deleteNote(const QString& noteId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM notes WHERE id = ?"));
    query.addBindValue(noteId);
    return query.exec();
}

bool Store::markNoteDone(const QString& noteId, const QString& doneAt, const QString& doneBy)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("UPDATE notes SET done_at = ?, done_by = ?, updated_at = ? WHERE id = ?"));
    query.addBindValue(doneAt);
    query.addBindValue(doneBy);
    query.addBindValue(doneAt);
    query.addBindValue(noteId);
    return query.exec();
}

bool Store::deleteNotesOfBoard(const QString& boardId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM notes WHERE board_id = ?"));
    query.addBindValue(boardId);
    return query.exec();
}

bool Store::beginTransaction()
{
    return QSqlDatabase::database(m_connectionName, false).transaction();
}

bool Store::commitTransaction()
{
    return QSqlDatabase::database(m_connectionName, false).commit();
}

void Store::rollbackTransaction()
{
    QSqlDatabase::database(m_connectionName, false).rollback();
}

QList<protocol::Activity> Store::loadActivities(const QString& spaceId) const
{
    QList<protocol::Activity> activities;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT %1 FROM activities WHERE space_id = ? "
                                 "ORDER BY created_at, length(id), id")
                      .arg(QLatin1String(kActivityColumns)));
    query.addBindValue(spaceId);
    if (!query.exec()) {
        return activities;
    }
    while (query.next()) {
        activities.append(activityFromQuery(query));
    }
    return activities;
}

std::optional<protocol::Activity> Store::loadActivity(const QString& activityId) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT %1 FROM activities WHERE id = ?").arg(QLatin1String(kActivityColumns)));
    query.addBindValue(activityId);
    if (!query.exec() || !query.next()) {
        return std::nullopt;
    }
    return activityFromQuery(query);
}

bool Store::saveActivity(const protocol::Activity& activity)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO activities (id, terminal_id, space_id, text, author, current, "
                                 "created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(activity.id);
    query.addBindValue(activity.terminalId);
    query.addBindValue(activity.spaceId);
    query.addBindValue(nonNull(activity.text));
    query.addBindValue(nonNull(activity.author));
    query.addBindValue(activity.current ? 1 : 0);
    query.addBindValue(nonNull(activity.createdAt));
    query.addBindValue(nonNull(activity.updatedAt));
    return query.exec();
}

bool Store::deleteActivity(const QString& activityId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM activities WHERE id = ?"));
    query.addBindValue(activityId);
    return query.exec();
}

bool Store::deleteActivitiesOfTerminal(const QString& terminalId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM activities WHERE terminal_id = ?"));
    query.addBindValue(terminalId);
    return query.exec();
}

bool Store::deleteActivitiesOfSpace(const QString& spaceId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM activities WHERE space_id = ?"));
    query.addBindValue(spaceId);
    return query.exec();
}

QList<protocol::AgentWorktree> Store::loadAgentWorktrees(const QString& terminalId) const
{
    QList<protocol::AgentWorktree> worktrees;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT %1 FROM agent_worktrees WHERE terminal_id = ? ORDER BY created_at, path")
                      .arg(QLatin1String(kWorktreeColumns)));
    query.addBindValue(terminalId);
    if (!query.exec()) {
        return worktrees;
    }
    while (query.next()) {
        worktrees.append(worktreeFromQuery(query));
    }
    return worktrees;
}

QList<protocol::AgentWorktree> Store::loadAgentWorktreesOfSpace(const QString& spaceId) const
{
    QList<protocol::AgentWorktree> worktrees;
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("SELECT %1 FROM agent_worktrees WHERE space_id = ? ORDER BY created_at, path")
                      .arg(QLatin1String(kWorktreeColumns)));
    query.addBindValue(spaceId);
    if (!query.exec()) {
        return worktrees;
    }
    while (query.next()) {
        worktrees.append(worktreeFromQuery(query));
    }
    return worktrees;
}

bool Store::saveAgentWorktree(const protocol::AgentWorktree& worktree)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO agent_worktrees (terminal_id, space_id, path, base, created_at) "
                                 "VALUES (?, ?, ?, ?, ?)"));
    query.addBindValue(worktree.terminalId);
    query.addBindValue(worktree.spaceId);
    query.addBindValue(worktree.path);
    query.addBindValue(nonNull(worktree.base));
    query.addBindValue(nonNull(worktree.createdAt));
    return query.exec();
}

bool Store::deleteAgentWorktree(const QString& terminalId, const QString& path)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM agent_worktrees WHERE terminal_id = ? AND path = ?"));
    query.addBindValue(terminalId);
    query.addBindValue(path);
    return query.exec();
}

bool Store::deleteAgentWorktreesOfTerminal(const QString& terminalId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM agent_worktrees WHERE terminal_id = ?"));
    query.addBindValue(terminalId);
    return query.exec();
}

bool Store::deleteAgentWorktreesOfSpace(const QString& spaceId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM agent_worktrees WHERE space_id = ?"));
    query.addBindValue(spaceId);
    return query.exec();
}

bool Store::open(const QString& path)
{
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(path);
    if (!db.open()) {
        m_error = db.lastError().text();
        return false;
    }
    QSqlQuery pragma(db);
    if (!pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"))) {
        m_error = pragma.lastError().text();
        return false;
    }
    return createSchema();
}

bool Store::createSchema()
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery query(db);
    const QStringList statements {
        QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS spaces (id TEXT PRIMARY KEY, name TEXT NOT NULL, "
                       "cwd TEXT NOT NULL, ord INTEGER NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS terminals (id TEXT PRIMARY KEY, space_id TEXT NOT NULL, "
                       "name TEXT NOT NULL, cwd TEXT NOT NULL, command_json TEXT NOT NULL, agent TEXT, "
                       "agent_session TEXT, ord INTEGER NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS notes (id TEXT PRIMARY KEY, board_id TEXT NOT NULL, "
                       "title TEXT NOT NULL, body TEXT NOT NULL, color TEXT NOT NULL, tags_json TEXT NOT NULL, "
                       "author TEXT NOT NULL, assignee TEXT NOT NULL, links_json TEXT NOT NULL, x INTEGER NOT NULL, "
                       "y INTEGER NOT NULL, created_at TEXT NOT NULL, updated_at TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS notes_board ON notes (board_id)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS activities (id TEXT PRIMARY KEY, terminal_id TEXT NOT NULL, "
                       "space_id TEXT NOT NULL, text TEXT NOT NULL, author TEXT NOT NULL, "
                       "current INTEGER NOT NULL DEFAULT 0, created_at TEXT NOT NULL, updated_at TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS activities_space ON activities (space_id)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS activities_terminal ON activities (terminal_id)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS agent_worktrees (terminal_id TEXT NOT NULL, space_id TEXT NOT NULL, "
                       "path TEXT NOT NULL, base TEXT NOT NULL, created_at TEXT NOT NULL, "
                       "PRIMARY KEY (terminal_id, path))"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS agent_worktrees_space ON agent_worktrees (space_id)"),
    };
    for (const QString& statement : statements) {
        if (!query.exec(statement)) {
            m_error = query.lastError().text();
            return false;
        }
    }
    if (!addColumnIfMissing("spaces", "worktree_patterns_json", "TEXT NOT NULL DEFAULT '[]'")) {
        return false;
    }
    if (!addColumnIfMissing("terminals", "can_write_general", "INTEGER NOT NULL DEFAULT 0")) {
        return false;
    }
    if (!addColumnIfMissing("terminals", "is_manager", "INTEGER NOT NULL DEFAULT 0")) {
        return false;
    }
    if (!addColumnIfMissing("notes", "queue_position", "INTEGER NOT NULL DEFAULT 0")) {
        return false;
    }
    if (!addColumnIfMissing("notes", "done_at", "TEXT")) {
        return false;
    }
    if (!addColumnIfMissing("notes", "done_by", "TEXT")) {
        return false;
    }
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO meta (key, value) VALUES ('schema_version', ?)"));
    query.addBindValue(QLatin1String(kSchemaVersion));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    query.prepare(QStringLiteral("SELECT value FROM meta WHERE key = 'schema_version'"));
    if (!query.exec() || !query.next()) {
        m_error = QStringLiteral("versão do esquema ausente");
        return false;
    }
    const QString version = query.value(0).toString();
    if (upgradableSchemaVersion(version)) {
        query.prepare(QStringLiteral("UPDATE meta SET value = ? WHERE key = 'schema_version'"));
        query.addBindValue(QLatin1String(kSchemaVersion));
        if (!query.exec()) {
            m_error = query.lastError().text();
            return false;
        }
        return true;
    }
    if (version != QLatin1String(kSchemaVersion)) {
        m_error = QStringLiteral("versão do esquema não suportada: %1").arg(version);
        return false;
    }
    return true;
}

bool Store::addColumnIfMissing(const QString& table, const QString& column, const QString& definition)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery info(db);
    if (!info.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table))) {
        m_error = info.lastError().text();
        return false;
    }
    while (info.next()) {
        if (info.value(1).toString() == column) {
            return true;
        }
    }
    QSqlQuery alter(db);
    if (!alter.exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3").arg(table, column, definition))) {
        m_error = alter.lastError().text();
        return false;
    }
    return true;
}

}
