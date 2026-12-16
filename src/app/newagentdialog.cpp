#include "newagentdialog.h"

#include "dialogframe.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>

namespace belka::app {

namespace newagent {

QStringList agentKinds()
{
    return {QStringLiteral("claude"), QStringLiteral("codex"), QStringLiteral("gemini"), QStringLiteral("opencode"),
            QStringLiteral("cursor"), QStringLiteral("amp")};
}

QString defaultFolder(const herdr::Snapshot& snapshot, const QString& workspaceId)
{
    for (const herdr::Agent& agent : snapshot.agentsIn(workspaceId)) {
        if (!agent.cwd.isEmpty())
            return agent.cwd;
    }
    return QDir::homePath();
}

}

NewAgentDialog::NewAgentDialog(const QString& defaultFolder, QWidget* parent, bool plainTerminals)
    : QDialog(parent)
{
    setWindowTitle(plainTerminals ? QStringLiteral("Novo terminal") : QStringLiteral("Novo agente"));

    auto* form = new QFormLayout(this);
    m_name = new QLineEdit;
    m_name->setPlaceholderText(plainTerminals ? QStringLiteral("Nome (opcional)") : QStringLiteral("Nome do agente"));
    m_kind = new QComboBox;
    if (plainTerminals)
        m_kind->addItem(QStringLiteral("Terminal"), QString());
    for (const QString& kind : newagent::agentKinds())
        m_kind->addItem(kind, kind);
    m_folder = new QLineEdit(defaultFolder);
    auto* browse = new QPushButton(QStringLiteral("Escolher…"));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta do agente"), m_folder->text());
        if (!dir.isEmpty())
            m_folder->setText(dir);
    });
    auto* folderRow = new QHBoxLayout;
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(browse);
    form->addRow(QStringLiteral("Nome"), m_name);
    form->addRow(QStringLiteral("Tipo"), m_kind);
    form->addRow(QStringLiteral("Pasta"), folderRow);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Criar"));
    buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("primary"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);

    applyDialogFrame(this, DialogSizing::Content);
}

QString NewAgentDialog::agentName() const
{
    return m_name->text().trimmed();
}

QString NewAgentDialog::agentKind() const
{
    return m_kind->currentData().toString();
}

QString NewAgentDialog::folder() const
{
    return m_folder->text().trimmed();
}

}
