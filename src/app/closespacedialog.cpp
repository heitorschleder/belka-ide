#include "app/closespacedialog.h"

#include "theme/theme.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace belka::app {

namespace {

constexpr int kListLimit = 8;

QString dialogStyleSheet()
{
    return QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; } "
                          "QLabel#closeSpaceFiles { color: #7F8691; }");
}

QString confirmStyleSheet()
{
    return QStringLiteral("QPushButton { background: #B9534F; color: #FFFFFF; border: none; border-radius: 4px; "
                          "padding: 4px 12px; }");
}

QString terminalLine(const herdr::Agent& agent)
{
    const QString name = agent.title.toHtmlEscaped();
    switch (agent.status) {
    case herdr::AgentStatus::Blocked:
        return QStringLiteral("<span style='color:%1'>&#9679; %2 (bloqueado)</span>")
            .arg(theme::statusBlocked.name(), name);
    case herdr::AgentStatus::Working:
        return QStringLiteral("<span style='color:%1'>&#9679; %2 (trabalhando)</span>")
            .arg(theme::statusBlocked.name(), name);
    case herdr::AgentStatus::Done:
    case herdr::AgentStatus::Idle:
    case herdr::AgentStatus::Unknown:
        break;
    }
    return QStringLiteral("<span style='color:%1'>&#9675;</span> %2").arg(theme::textDim.name(), name);
}

}

QString closeSpaceTerminalsHtml(const QList<herdr::Agent>& terminals)
{
    if (terminals.isEmpty())
        return {};
    const int count = terminals.size();
    const QString intro = count == 1
        ? QStringLiteral("O terminal deste space será encerrado, incluindo o agente em execução.")
        : QStringLiteral("Os %1 terminais deste space serão encerrados, incluindo os agentes em execução.").arg(count);
    QString html = QStringLiteral("<p>%1</p>").arg(intro);
    for (int i = 0; i < qMin(count, kListLimit); ++i)
        html += QStringLiteral("<div>%1</div>").arg(terminalLine(terminals.at(i)));
    if (count > kListLimit)
        html += QStringLiteral("<div style='color:%1'>e mais %2</div>").arg(theme::textDim.name()).arg(count - kListLimit);
    return html;
}

QString closeSpaceNotesText(int noteCount)
{
    if (noteCount <= 0)
        return {};
    if (noteCount == 1)
        return QStringLiteral("O post-it do quadro deste space também será apagado.");
    return QStringLiteral("Os %1 post-its do quadro deste space também serão apagados.").arg(noteCount);
}

CloseSpaceDialog::CloseSpaceDialog(const QString& spaceName, const QList<herdr::Agent>& terminals, QWidget* parent)
    : CloseSpaceDialog(spaceName, terminals, 0, parent)
{
}

CloseSpaceDialog::CloseSpaceDialog(const QString& spaceName, const QList<herdr::Agent>& terminals, int noteCount,
                                   QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Fechar o space %1?").arg(spaceName));
    setStyleSheet(dialogStyleSheet());
    setMinimumWidth(440);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);

    const QString terminalsHtml = closeSpaceTerminalsHtml(terminals);
    if (!terminalsHtml.isEmpty()) {
        auto* body = new QLabel(terminalsHtml);
        body->setObjectName(QStringLiteral("closeSpaceTerminals"));
        body->setTextFormat(Qt::RichText);
        body->setWordWrap(true);
        layout->addWidget(body);
    }

    const QString notesText = closeSpaceNotesText(noteCount);
    if (!notesText.isEmpty()) {
        auto* notes = new QLabel(notesText);
        notes->setObjectName(QStringLiteral("closeSpaceNotes"));
        notes->setWordWrap(true);
        layout->addWidget(notes);
    }

    auto* files = new QLabel(QStringLiteral("Os arquivos e worktrees no disco não são apagados."));
    files->setObjectName(QStringLiteral("closeSpaceFiles"));
    files->setWordWrap(true);
    layout->addWidget(files);

    auto* buttons = new QDialogButtonBox;
    auto* confirm = buttons->addButton(QStringLiteral("Fechar space"), QDialogButtonBox::AcceptRole);
    confirm->setObjectName(QStringLiteral("confirmCloseSpace"));
    confirm->setStyleSheet(confirmStyleSheet());
    confirm->setAutoDefault(false);
    auto* cancel = buttons->addButton(QStringLiteral("Cancelar"), QDialogButtonBox::RejectRole);
    cancel->setObjectName(QStringLiteral("cancelCloseSpace"));
    cancel->setDefault(true);
    connect(confirm, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    layout->addWidget(buttons);
}

}
