#include "app/boardview.h"
#include "app/noteitem.h"
#include "backend/agentbackend.h"
#include "herdr/herdrtypes.h"

#include <QCoreApplication>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

using belka::app::BoardView;
using belka::app::NoteItem;
using belka::protocol::Note;

namespace {

Note makeNote(const QString& id, const QString& boardId, const QString& title, const QStringList& tags = {},
              const QString& author = QStringLiteral("user"))
{
    Note note;
    note.id = id;
    note.boardId = boardId;
    note.title = title;
    note.body = QStringLiteral("Corpo de teste\nSegunda linha");
    note.tags = tags;
    note.author = author;
    note.color = QStringLiteral("blue");
    note.x = 40;
    note.y = 40;
    return note;
}

class FakeNotesBackend : public belka::backend::AgentBackend {
public:
    explicit FakeNotesBackend(QObject* parent = nullptr) : AgentBackend(parent) {}

    QString name() const override { return QStringLiteral("fake"); }
    void start() override {}
    bool isConnected() const override { return true; }
    const belka::herdr::Snapshot& snapshot() const override { return m_snapshot; }
    QStringList attachCommand(const QString&) const override { return {}; }
    void createSpace(const QString&, const QString&, belka::backend::Done) override {}
    void renameSpace(const QString&, const QString&, belka::backend::Done) override {}
    void createTerminal(const QString&, const QString&, const QString&, const QString&,
                        belka::backend::Done) override {}
    void renameTerminal(const QString&, const QString&, belka::backend::Done) override {}
    void prompt(const QString&, const QString&, belka::backend::Done) override {}

    bool supportsNotes() const override { return m_supportsNotes; }

    void listNotes(const QString& boardId, belka::backend::NotesDone done) override
    {
        listed.append(boardId);
        QList<Note> result;
        for (const Note& note : notes) {
            if (note.boardId == boardId)
                result.append(note);
        }
        done(true, result, {});
    }

    void createNote(const Note& note, belka::backend::NoteDone done) override
    {
        Note created = note;
        created.id = QStringLiteral("n%1").arg(++m_sequence);
        notes.append(created);
        createdIds.append(created.id);
        done(true, created, {});
    }

    void updateNote(const Note& note, belka::backend::NoteDone done) override
    {
        replace(note);
        updatedIds.append(note.id);
        done(true, note, {});
    }

    void moveNote(const QString& noteId, int x, int y, belka::backend::NoteDone done) override
    {
        for (Note& note : notes) {
            if (note.id == noteId) {
                note.x = x;
                note.y = y;
                moves.append({noteId, QPoint(x, y)});
                done(true, note, {});
                return;
            }
        }
        done(false, {}, QStringLiteral("nota inexistente"));
    }

    void doneNote(const QString& noteId, belka::backend::Done done) override
    {
        for (int i = 0; i < notes.size(); ++i) {
            if (notes.at(i).id == noteId) {
                removed.insert(noteId, notes.takeAt(i));
                doneIds.append(noteId);
                done(true, noteId, {});
                return;
            }
        }
        done(false, {}, QStringLiteral("nota inexistente"));
    }

    void undoNote(const QString& undoToken, belka::backend::NoteDone done) override
    {
        const auto found = removed.find(undoToken);
        if (found == removed.end()) {
            done(false, {}, QStringLiteral("token inválido"));
            return;
        }
        const Note restored = found.value();
        removed.erase(found);
        notes.append(restored);
        undoneIds.append(undoToken);
        done(true, restored, {});
    }

    void setSupportsNotes(bool supported) { m_supportsNotes = supported; }
    void setSnapshot(const belka::herdr::Snapshot& snapshot) { m_snapshot = snapshot; }

    QList<Note> notes;
    QStringList listed;
    QStringList createdIds;
    QStringList updatedIds;
    QStringList doneIds;
    QStringList undoneIds;
    QList<QPair<QString, QPoint>> moves;

private:
    void replace(const Note& note)
    {
        for (Note& existing : notes) {
            if (existing.id == note.id) {
                existing = note;
                return;
            }
        }
    }

    belka::herdr::Snapshot m_snapshot;
    QHash<QString, Note> removed;
    bool m_supportsNotes = true;
    int m_sequence = 0;
};

belka::herdr::Snapshot makeSnapshot()
{
    belka::herdr::Snapshot snapshot;
    belka::herdr::Workspace workspace;
    workspace.id = QStringLiteral("w1");
    workspace.label = QStringLiteral("demo-app");
    snapshot.workspaces.append(workspace);
    belka::herdr::Agent agent;
    agent.paneId = QStringLiteral("w1:p1");
    agent.workspaceId = QStringLiteral("w1");
    agent.agent = QStringLiteral("claude");
    agent.title = QStringLiteral("worker1");
    agent.status = belka::herdr::AgentStatus::Working;
    snapshot.agents.append(agent);
    return snapshot;
}

}

class tst_BoardView : public QObject {
    Q_OBJECT

private slots:
    void opensGeneralBoardAndListsItsNotes();
    void addNoteCreatesAndOpensPanel();
    void draggedNoteCallsMoveNote();
    void doneRemovesNoteAndUndoRestoresIt();
    void agentDoneShowsToastAndAttention();
    void tagFilterHidesOtherNotes();
    void authorChipCyclesFilter();
    void unsupportedBackendShowsMessage();
    void saveScreenshotsWhenRequested();
};

void tst_BoardView::opensGeneralBoardAndListsItsNotes()
{
    FakeNotesBackend backend;
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Ideia geral")),
                     makeNote(QStringLiteral("w1-1"), QStringLiteral("w1"), QStringLiteral("Do space"))};

    BoardView view;
    view.resize(1000, 700);
    view.show();
    QSignalSpy status(&view, &BoardView::statusMessage);
    view.setActive(true);
    view.setBackend(&backend);
    view.setSnapshot(backend.snapshot());

    QCOMPARE(backend.listed.last(), QStringLiteral("general"));
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-g1")));
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-w1-1")));
    QCOMPARE(status.last().first().toString(), QStringLiteral("1 post-it"));
}

void tst_BoardView::addNoteCreatesAndOpensPanel()
{
    FakeNotesBackend backend;
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);

    view.findChild<QPushButton*>(QStringLiteral("addNote"))->click();

    QCOMPARE(backend.createdIds.size(), 1);
    auto* title = view.findChild<QLineEdit*>(QStringLiteral("noteTitle"));
    QVERIFY(title);
    QCOMPARE(title->text(), QStringLiteral("Novo post-it"));
    QVERIFY(title->isVisibleTo(&view));
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-n1")));
}

void tst_BoardView::draggedNoteCallsMoveNote()
{
    FakeNotesBackend backend;
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Arrastar"))};
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);

    auto* item = view.findChild<NoteItem*>(QStringLiteral("note-g1"));
    QVERIFY(item);
    item->move(300, 200);
    emit item->dragFinished(QStringLiteral("g1"), item->pos());

    QCOMPARE(backend.moves.size(), 1);
    QCOMPARE(backend.moves.first().first, QStringLiteral("g1"));
    QCOMPARE(backend.moves.first().second, QPoint(300, 200));
}

void tst_BoardView::doneRemovesNoteAndUndoRestoresIt()
{
    FakeNotesBackend backend;
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Concluir"))};
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);

    emit view.findChild<NoteItem*>(QStringLiteral("note-g1"))->doneRequested(QStringLiteral("g1"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    QCOMPARE(backend.doneIds, QStringList{QStringLiteral("g1")});
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g1")));
    auto* undoLabel = view.findChild<QLabel*>(QStringLiteral("undoLabel"));
    QVERIFY(undoLabel->isVisibleTo(&view));
    QVERIFY(undoLabel->text().contains(QStringLiteral("Concluir")));

    view.findChild<QPushButton*>(QStringLiteral("undoButton"))->click();

    QCOMPARE(backend.undoneIds, QStringList{QStringLiteral("g1")});
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-g1")));
    QVERIFY(!undoLabel->isVisibleTo(&view));
}

void tst_BoardView::agentDoneShowsToastAndAttention()
{
    FakeNotesBackend backend;
    backend.setSnapshot(makeSnapshot());
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Tarefa"))};
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);
    view.setSnapshot(backend.snapshot());
    QSignalSpy attention(&view, &BoardView::attentionChanged);

    emit backend.noteDone(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Tarefa"),
                          QStringLiteral("w1:p1"));

    auto* toast = view.findChild<QLabel*>(QStringLiteral("agentToast"));
    QVERIFY(toast->isVisibleTo(&view));
    QCOMPARE(toast->text(), QStringLiteral("worker1 concluiu: Tarefa"));
    QCOMPARE(attention.count(), 1);
    QCOMPARE(attention.last().first().toBool(), true);
    QVERIFY(view.hasAttention());

    view.setActive(true);
    QVERIFY(!view.hasAttention());
    QCOMPARE(attention.last().first().toBool(), false);
}

void tst_BoardView::tagFilterHidesOtherNotes()
{
    FakeNotesBackend backend;
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Bug"), {QStringLiteral("bug")}),
                     makeNote(QStringLiteral("g2"), QStringLiteral("general"), QStringLiteral("Feature"),
                              {QStringLiteral("feature")})};
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);

    view.findChild<QToolButton*>(QStringLiteral("tagChip-bug"))->click();

    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g1"))->isHidden());
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-g2"))->isHidden());
}

void tst_BoardView::authorChipCyclesFilter()
{
    FakeNotesBackend backend;
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Minha")),
                     makeNote(QStringLiteral("g2"), QStringLiteral("general"), QStringLiteral("Do agente"), {},
                              QStringLiteral("w1:p1"))};
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);
    auto* chip = view.findChild<QToolButton*>(QStringLiteral("authorFilter"));
    QVERIFY(chip);

    QCOMPARE(chip->text(), QStringLiteral("autor: todos"));
    QVERIFY(!chip->isChecked());

    chip->click();
    QCOMPARE(chip->text(), QStringLiteral("autor: agentes"));
    QVERIFY(chip->isChecked());
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-g1"))->isHidden());
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g2"))->isHidden());

    chip->click();
    QCOMPARE(chip->text(), QStringLiteral("autor: pessoa"));
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g1"))->isHidden());
    QVERIFY(view.findChild<NoteItem*>(QStringLiteral("note-g2"))->isHidden());

    chip->click();
    QCOMPARE(chip->text(), QStringLiteral("autor: todos"));
    QVERIFY(!chip->isChecked());
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g1"))->isHidden());
    QVERIFY(!view.findChild<NoteItem*>(QStringLiteral("note-g2"))->isHidden());
}

void tst_BoardView::unsupportedBackendShowsMessage()
{
    FakeNotesBackend backend;
    backend.setSupportsNotes(false);
    BoardView view;
    view.resize(1000, 700);
    view.show();
    view.setBackend(&backend);

    auto* message = view.findChild<QLabel*>(QStringLiteral("boardUnsupported"));
    QVERIFY(message->isVisibleTo(&view));
    QVERIFY(message->text().contains(QStringLiteral("servidor da Belka")));
    QVERIFY(!view.findChild<QPushButton*>(QStringLiteral("addNote"))->isEnabled());
}

void tst_BoardView::saveScreenshotsWhenRequested()
{
    const QString dir = qEnvironmentVariable("BELKA_BOARD_SHOTS");
    if (dir.isEmpty())
        QSKIP("BELKA_BOARD_SHOTS nao definido");

    FakeNotesBackend backend;
    backend.setSnapshot(makeSnapshot());
    backend.notes = {makeNote(QStringLiteral("g1"), QStringLiteral("general"), QStringLiteral("Revisar contrato"),
                              {QStringLiteral("feature")}),
                     makeNote(QStringLiteral("g2"), QStringLiteral("general"), QStringLiteral("Confirmar porta"),
                              {QStringLiteral("bug")}, QStringLiteral("w1:p1")),
                     makeNote(QStringLiteral("g3"), QStringLiteral("general"), QStringLiteral("Ideia do quadro"))};
    backend.notes[1].x = 300;
    backend.notes[1].y = 40;
    backend.notes[1].color = QStringLiteral("yellow");
    backend.notes[2].x = 40;
    backend.notes[2].y = 240;
    backend.notes[2].color = QStringLiteral("green");

    BoardView view;
    view.resize(1280, 760);
    view.show();
    view.setBackend(&backend);
    view.setSnapshot(backend.snapshot());
    view.setActive(true);
    emit view.findChild<NoteItem*>(QStringLiteral("note-g1"))->selected(QStringLiteral("g1"));
    QTest::qWait(50);
    QVERIFY(view.grab().save(dir + QStringLiteral("/77-board-painel.png")));

    view.findChild<NoteItem*>(QStringLiteral("note-g1"))->doneRequested(QStringLiteral("g1"));
    QTest::qWait(50);
    QVERIFY(view.grab().save(dir + QStringLiteral("/77-board-aviso.png")));
}

QTEST_MAIN(tst_BoardView)
#include "tst_boardview.moc"
