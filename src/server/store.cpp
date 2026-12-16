#include "server/store.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace belka::server {

namespace {

constexpr auto kSchemaVersion = "1";

QString commandToJson(const QStringList& command)
{
    QJsonArray array;
    for (const QString& argument : command) {
        array.append(argument);
    }
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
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
    query.exec(QStringLiteral("SELECT id, space_id, name, cwd, command_json, agent, agent_session, ord "
                              "FROM terminals ORDER BY ord, id"));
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
                                 "(id, space_id, name, cwd, command_json, agent, agent_session, ord) "
                                 "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(terminal.id);
    query.addBindValue(terminal.spaceId);
    query.addBindValue(terminal.name);
    query.addBindValue(terminal.cwd);
    query.addBindValue(commandToJson(stored.command));
    query.addBindValue(terminal.agent);
    query.addBindValue(terminal.agentSession);
    query.addBindValue(terminal.order);
    return query.exec();
}

bool Store::deleteTerminal(const QString& terminalId)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName, false));
    query.prepare(QStringLiteral("DELETE FROM terminals WHERE id = ?"));
    query.addBindValue(terminalId);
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
    if (query.value(0).toString() != QLatin1String(kSchemaVersion)) {
        m_error = QStringLiteral("versão do esquema não suportada: %1").arg(query.value(0).toString());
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
