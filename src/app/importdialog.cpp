#include "app/importdialog.h"

#include "backend/agentbackend.h"
#include "dialogframe.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <utility>

namespace belka::app {

namespace {

QString agentCountText(int count)
{
    return count == 1 ? QStringLiteral("1 agente") : QStringLiteral("%1 agentes").arg(count);
}

}

ImportDialog::ImportDialog(const herdr::Snapshot& herdrSnap, backend::AgentBackend* belka, QWidget* parent)
    : QDialog(parent),
      m_belka(belka),
      m_items(backend::planImport(herdrSnap, belka->snapshot()))
{
    setWindowTitle(QStringLiteral("Importar do herdr"));

    auto* layout = new QVBoxLayout(this);
    auto* intro = new QLabel(QStringLiteral("Escolha os spaces do herdr para criar na Belka. "
                                            "Agentes com sessão voltam com claude --resume."));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto* list = new QWidget;
    auto* listLayout = new QVBoxLayout(list);
    for (const backend::ImportItem& item : m_items) {
        const QString text = QStringLiteral("%1 — %2%3")
                                 .arg(item.name, agentCountText(item.agents.size()),
                                      item.alreadyExists ? QStringLiteral(" (já existe)") : QString());
        auto* box = new QCheckBox(text);
        box->setChecked(!item.alreadyExists);
        m_boxes.append(box);
        listLayout->addWidget(box);
    }
    if (m_items.isEmpty()) {
        listLayout->addWidget(new QLabel(QStringLiteral("Nenhum space no herdr para importar.")));
    }
    listLayout->addStretch(1);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(list);
    layout->addWidget(scroll, 1);

    m_progress = new QProgressBar;
    m_progress->hide();
    layout->addWidget(m_progress);

    m_summary = new QLabel;
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

    m_importButton = new QPushButton(QStringLiteral("Importar"));
    m_importButton->setObjectName(QStringLiteral("primary"));
    m_importButton->setEnabled(!m_items.isEmpty());
    m_closeButton = new QPushButton(QStringLiteral("Cancelar"));
    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(m_importButton);
    buttons->addWidget(m_closeButton);
    layout->addLayout(buttons);

    connect(m_importButton, &QPushButton::clicked, this, &ImportDialog::startImport);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);

    applyDialogFrame(this, DialogSizing::Resizable, QStringLiteral("import-herdr"));
}

void ImportDialog::startImport()
{
    QList<backend::ImportItem> selected;
    for (int i = 0; i < m_boxes.size(); ++i) {
        if (m_boxes.at(i)->isChecked()) {
            selected.append(m_items.at(i));
        }
    }
    if (selected.isEmpty()) {
        m_summary->setText(QStringLiteral("Nenhum space selecionado."));
        return;
    }

    for (QCheckBox* box : std::as_const(m_boxes)) {
        box->setEnabled(false);
    }
    m_importButton->setEnabled(false);
    m_progress->setRange(0, selected.size());
    m_progress->setValue(0);
    m_progress->show();
    m_summary->clear();
    m_errors.clear();

    const QPointer<ImportDialog> self(this);
    backend::runImport(selected, m_belka, [self, total = selected.size()](int done, int, const QString& error) {
        if (self) {
            self->handleProgress(done, total, error);
        }
    });
}

void ImportDialog::handleProgress(int done, int total, const QString& error)
{
    m_progress->setValue(done);
    if (!error.isEmpty()) {
        m_errors.append(error);
    }
    if (done >= total) {
        showSummary(total);
    }
}

void ImportDialog::showSummary(int total)
{
    const int failed = m_errors.size();
    const int imported = total - failed;
    const QString spaces = imported == 1 ? QStringLiteral("1 space importado")
                                         : QStringLiteral("%1 spaces importados").arg(imported);
    QString text = spaces;
    if (failed > 0) {
        text += QStringLiteral("\n%1 com erro:\n%2").arg(failed).arg(m_errors.join(QLatin1Char('\n')));
    }
    m_summary->setText(text);
    m_closeButton->setText(QStringLiteral("Fechar"));
}

}
