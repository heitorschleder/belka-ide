#include "newagentdialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QPushButton>

namespace belka::app {

namespace newagent {

QStringList agentKinds()
{
    return {QStringLiteral("claude"), QStringLiteral("codex"), QStringLiteral("gemini"), QStringLiteral("opencode"),
            QStringLiteral("cursor"), QStringLiteral("amp")};
}

QStringList tabCreateArgs(const QString& workspaceId, const QString& cwd, const QString& label)
{
    return {QStringLiteral("tab"), QStringLiteral("create"), QStringLiteral("--workspace"), workspaceId,
            QStringLiteral("--cwd"), cwd, QStringLiteral("--label"), label, QStringLiteral("--no-focus")};
}

QStringList agentStartArgs(const QString& name, const QString& kind, const QString& paneId)
{
    return {QStringLiteral("agent"), QStringLiteral("start"), name, QStringLiteral("--kind"), kind,
            QStringLiteral("--pane"), paneId};
}

QString paneIdFromTabCreate(const QByteArray& stdoutJson)
{
    const QJsonDocument document = QJsonDocument::fromJson(stdoutJson);
    if (!document.isObject())
        return {};
    const QJsonObject root = document.object();
    const QJsonObject rootPane = root.value(QStringLiteral("root_pane")).toObject();
    if (rootPane.contains(QStringLiteral("pane_id")))
        return rootPane.value(QStringLiteral("pane_id")).toString();
    return root.value(QStringLiteral("pane_id")).toString();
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

NewAgentDialog::NewAgentDialog(const QString& defaultFolder, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Novo agente"));
    setStyleSheet(QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; }"));

    auto* form = new QFormLayout(this);
    m_name = new QLineEdit;
    m_name->setPlaceholderText(QStringLiteral("Nome do agente"));
    m_kind = new QComboBox;
    m_kind->addItems(newagent::agentKinds());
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
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
}

QString NewAgentDialog::agentName() const
{
    return m_name->text().trimmed();
}

QString NewAgentDialog::agentKind() const
{
    return m_kind->currentText();
}

QString NewAgentDialog::folder() const
{
    return m_folder->text().trimmed();
}

}
