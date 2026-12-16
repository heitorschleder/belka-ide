#include "server/store.h"

#include <QTemporaryDir>
#include <QTest>

using belka::protocol::Space;
using belka::protocol::Terminal;
using belka::server::Store;
using belka::server::StoredTerminal;

class TstStore : public QObject {
    Q_OBJECT

private slots:
    void savesAndLoadsSpacesAndTerminals();
    void nextIdNeverRepeatsAfterReopen();
    void keepsWorktreePatternsAcrossReopen();
};

void TstStore::savesAndLoadsSpacesAndTerminals()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        Store store(dir.path());
        QVERIFY(store.isOpen());

        Space space;
        space.id = QStringLiteral("s1");
        space.name = QStringLiteral("demo");
        space.cwd = QStringLiteral("/tmp/demo");
        QVERIFY(store.saveSpace(space));

        StoredTerminal stored;
        stored.terminal.id = QStringLiteral("t1");
        stored.terminal.spaceId = QStringLiteral("s1");
        stored.terminal.name = QStringLiteral("claude");
        stored.terminal.cwd = QStringLiteral("/tmp/demo");
        stored.terminal.agent = QStringLiteral("claude");
        stored.terminal.agentSession = QStringLiteral("uuid-1");
        stored.terminal.order = 2;
        stored.command = {QStringLiteral("claude"), QStringLiteral("--verbose")};
        QVERIFY(store.saveTerminal(stored));
    }

    Store reopened(dir.path());
    QVERIFY(reopened.isOpen());

    const QList<Space> spaces = reopened.loadSpaces();
    QCOMPARE(spaces.size(), 1);
    QCOMPARE(spaces.first().name, QStringLiteral("demo"));

    const QList<StoredTerminal> terminals = reopened.loadTerminals();
    QCOMPARE(terminals.size(), 1);
    const Terminal& terminal = terminals.first().terminal;
    QCOMPARE(terminal.agentSession, QStringLiteral("uuid-1"));
    QCOMPARE(terminal.order, 2);
    QVERIFY(!terminal.alive);
    QCOMPARE(terminals.first().command, (QStringList {QStringLiteral("claude"), QStringLiteral("--verbose")}));

    QVERIFY(reopened.deleteSpace(QStringLiteral("s1")));
    QVERIFY(reopened.loadSpaces().isEmpty());
    QVERIFY(reopened.loadTerminals().isEmpty());
}

void TstStore::nextIdNeverRepeatsAfterReopen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        Store store(dir.path());
        QVERIFY(store.isOpen());
        QCOMPARE(store.nextId(QStringLiteral("s")), QStringLiteral("s1"));
        QCOMPARE(store.nextId(QStringLiteral("s")), QStringLiteral("s2"));
        QCOMPARE(store.nextId(QStringLiteral("t")), QStringLiteral("t1"));
    }
    Store reopened(dir.path());
    QVERIFY(reopened.isOpen());
    QCOMPARE(reopened.nextId(QStringLiteral("s")), QStringLiteral("s3"));
    QCOMPARE(reopened.nextId(QStringLiteral("t")), QStringLiteral("t2"));
}

void TstStore::keepsWorktreePatternsAcrossReopen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        Store store(dir.path());
        QVERIFY(store.isOpen());
        Space space;
        space.id = QStringLiteral("s1");
        space.name = QStringLiteral("demo");
        space.cwd = QStringLiteral("/tmp/demo");
        space.worktreePatterns = {QStringLiteral(".worktrees/*/*"), QStringLiteral("../demo-wt/*")};
        QVERIFY(store.saveSpace(space));
    }
    Store reopened(dir.path());
    QVERIFY(reopened.isOpen());
    const QList<Space> spaces = reopened.loadSpaces();
    QCOMPARE(spaces.size(), 1);
    QCOMPARE(spaces.first().worktreePatterns,
             (QStringList {QStringLiteral(".worktrees/*/*"), QStringLiteral("../demo-wt/*")}));
}

QTEST_GUILESS_MAIN(TstStore)
#include "tst_store.moc"
