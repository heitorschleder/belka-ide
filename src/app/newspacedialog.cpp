#include "newspacedialog.h"

#include "dialogframe.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>

namespace belka::app {

NewSpaceDialog::NewSpaceDialog(const QString& defaultFolder, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Novo space"));

    auto* form = new QFormLayout(this);
    m_name = new QLineEdit;
    m_name->setPlaceholderText(QStringLiteral("Nome do space"));
    m_folder = new QLineEdit(defaultFolder);
    auto* browse = new QPushButton(QStringLiteral("Escolher…"));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta do space"), m_folder->text());
        if (!dir.isEmpty())
            m_folder->setText(dir);
    });
    auto* folderRow = new QHBoxLayout;
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(browse);
    form->addRow(QStringLiteral("Nome"), m_name);
    form->addRow(QStringLiteral("Pasta"), folderRow);

    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    auto* cancel = new QPushButton(QStringLiteral("Cancelar"));
    auto* create = new QPushButton(QStringLiteral("Criar"));
    create->setObjectName(QStringLiteral("primary"));
    create->setDefault(true);
    connect(create, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(cancel);
    footer->addWidget(create);
    form->addRow(footer);

    applyDialogFrame(this, DialogSizing::Content);
}

QString NewSpaceDialog::spaceName() const
{
    return m_name->text().trimmed();
}

QString NewSpaceDialog::folder() const
{
    return m_folder->text();
}

}
