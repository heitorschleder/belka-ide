#include "agentinstructions.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace belka::app::agentinstructions {

namespace {

const QString kBegin = QStringLiteral("<!-- belka:begin -->");
const QString kEnd = QStringLiteral("<!-- belka:end -->");

struct Span {
    qsizetype begin = -1;
    qsizetype end = -1;

    bool valid() const { return begin >= 0; }
};

Span findBlock(const QString& content)
{
    const qsizetype begin = content.indexOf(kBegin);
    if (begin < 0)
        return {};
    const qsizetype endMarker = content.indexOf(kEnd, begin + kBegin.size());
    if (endMarker < 0)
        return {};
    return {begin, endMarker + kEnd.size()};
}

QString innerText(const QString& content, const Span& span)
{
    const qsizetype start = span.begin + kBegin.size();
    const qsizetype length = span.end - kEnd.size() - start;
    return content.mid(start, length).trimmed();
}

}

QString instructionsText()
{
    return QStringLiteral(
        "## Belka IDE\n"
        "\n"
        "- Ao criar ou entrar numa worktree para trabalhar, chame `set_worktree` com o caminho dela. "
        "Ao terminar ou abandonar, chame `clear_worktree`. É assim que a Belka sabe o que revisar.\n"
        "- Mantenha a sua lista de atividades em dia, com uma atividade por tarefa: `add_activity`, "
        "`start_activity` ao começar e `done_activity` ao terminar.\n"
        "- Anote pendências, ideias e decisões no quadro com `add_note`, em vez de deixá-las só no chat.\n"
        "- A ordem de implantação é a fila do quadro (post-its com `fila: N`), definida pela pessoa. "
        "O próximo trabalho é o `fila: 1`. Só a pessoa mexe na fila.\n"
        "- Ao começar um post-it, assuma-o com `assign_to_me`; ao entregar, marque-o como feito com `done_note`.");
}

QString promptText()
{
    return QStringLiteral(
        "Informe à Belka a worktree em que você está trabalhando: chame set_worktree com o caminho dela. "
        "Faça isso sempre que criar ou entrar numa worktree, e clear_worktree ao terminar.");
}

QString activityPromptText()
{
    return QStringLiteral(
        "A Belka mostra o que cada agente está fazendo, na tela Atividade. "
        "Mantenha a sua lista de atividades em dia pelo MCP da Belka, com uma atividade por tarefa: "
        "add_activity ao planejar, start_activity ao começar e done_activity ao terminar. "
        "Comece agora registrando o que você está fazendo.");
}

QString blockText()
{
    return kBegin + QLatin1Char('\n') + instructionsText() + QLatin1Char('\n') + kEnd;
}

BlockState blockState(const QString& content)
{
    const Span span = findBlock(content);
    if (!span.valid())
        return BlockState::NotInstalled;
    return innerText(content, span) == instructionsText().trimmed() ? BlockState::Installed : BlockState::Outdated;
}

QString installBlock(const QString& content)
{
    const QString block = blockText();
    const Span span = findBlock(content);
    if (span.valid())
        return content.left(span.begin) + block + content.mid(span.end);
    if (content.isEmpty())
        return block + QLatin1Char('\n');
    const QString head = content.endsWith(QLatin1Char('\n')) ? content : content + QLatin1Char('\n');
    return head + QLatin1Char('\n') + block + QLatin1Char('\n');
}

QString removeBlock(const QString& content)
{
    const Span span = findBlock(content);
    if (!span.valid())
        return content;
    QString before = content.left(span.begin);
    QString after = content.mid(span.end);
    if (after.startsWith(QLatin1Char('\n')))
        after.remove(0, 1);
    if (before.endsWith(QStringLiteral("\n\n")))
        before.chop(1);
    return before + after;
}

QString expandHome(const QString& path)
{
    if (path == QLatin1String("~"))
        return QDir::homePath();
    if (path.startsWith(QStringLiteral("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

QString readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

bool writeFile(const QString& path, const QString& content, QString* error)
{
    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        if (error)
            *error = QStringLiteral("Não foi possível criar a pasta %1").arg(info.absolutePath());
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.write(content.toUtf8());
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

}
