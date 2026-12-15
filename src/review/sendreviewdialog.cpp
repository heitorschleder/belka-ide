#include "review/sendreviewdialog.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <functional>

namespace belka::review {

struct SendReviewDialog::Private {
    const ReviewSession* session = nullptr;
    QString paneId;
    bool agentBlocked = false;
    QRadioButton* agentRadio = nullptr;
    QRadioButton* pullRequestRadio = nullptr;
    QLabel* blockedHint = nullptr;
    QSpinBox* pullRequestSpin = nullptr;
    QPlainTextEdit* preview = nullptr;
    QPushButton* sendButton = nullptr;
    std::function<void()> refresh;
};

SendReviewDialog::SendReviewDialog(const ReviewSession& session, const QString& paneId, const QString& agentName,
                                   bool agentBlocked, QWidget* parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->session = &session;
    d->paneId = paneId;
    d->agentBlocked = agentBlocked;

    setWindowTitle(tr("Enviar revisão"));
    resize(640, 480);
    setStyleSheet(QStringLiteral(
        "QDialog { background: #2B2D30; }"
        "QLabel, QRadioButton { color: #C8CCD4; background: transparent; }"
        "QSpinBox { background: #1E1F22; color: #C8CCD4; border: 1px solid #3C3E42; padding: 2px 4px; }"
        "QPlainTextEdit { background: #1E1F22; color: #BCBEC4; border: 1px solid #3C3E42; }"
        "QPushButton { color: #C8CCD4; background: #3C3F41; border: none; padding: 5px 14px; }"
        "QPushButton#send { background: #3574F0; color: #FFFFFF; }"
        "QPushButton#send:disabled { background: #3C3E42; color: #7F8691; }"));

    d->agentRadio = new QRadioButton(tr("Prompt para o agente %1").arg(agentName), this);
    d->agentRadio->setEnabled(!agentBlocked);

    d->blockedHint = new QLabel(
        tr("O agente está aguardando permissão. Responda no terminal antes de enviar."), this);
    d->blockedHint->setStyleSheet(QStringLiteral("color: #E5A23B;"));
    d->blockedHint->setVisible(agentBlocked);

    d->pullRequestRadio = new QRadioButton(tr("Comentários no PR"), this);

    auto* prLabel = new QLabel(tr("Número do PR"), this);
    d->pullRequestSpin = new QSpinBox(this);
    d->pullRequestSpin->setRange(0, 999999);
    d->pullRequestSpin->setSpecialValueText(tr("não informado"));

    auto* prRow = new QHBoxLayout;
    prRow->addWidget(prLabel);
    prRow->addWidget(d->pullRequestSpin);
    prRow->addStretch();

    d->preview = new QPlainTextEdit(this);
    d->preview->setReadOnly(true);
    QFont mono(QStringLiteral("JetBrains Mono"));
    mono.setStyleHint(QFont::Monospace);
    d->preview->setFont(mono);

    d->sendButton = new QPushButton(tr("Enviar (%1)").arg(session.count(paneId)), this);
    d->sendButton->setObjectName(QStringLiteral("send"));
    auto* cancelButton = new QPushButton(tr("Cancelar"), this);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancelButton);
    buttons->addWidget(d->sendButton);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(d->agentRadio);
    layout->addWidget(d->blockedHint);
    layout->addWidget(d->pullRequestRadio);
    layout->addLayout(prRow);
    layout->addWidget(d->preview, 1);
    layout->addLayout(buttons);

    d->refresh = [this] {
        d->pullRequestSpin->setEnabled(destination() == Destination::PullRequest);
        d->preview->setPlainText(previewText());
        d->sendButton->setEnabled(canSend());
    };

    connect(d->agentRadio, &QRadioButton::toggled, this, d->refresh);
    connect(d->pullRequestRadio, &QRadioButton::toggled, this, d->refresh);
    connect(d->pullRequestSpin, &QSpinBox::valueChanged, this, d->refresh);
    connect(d->sendButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    setDestination(agentBlocked ? Destination::PullRequest : Destination::Agent);
    d->refresh();
}

SendReviewDialog::~SendReviewDialog() = default;

SendReviewDialog::Destination SendReviewDialog::destination() const
{
    return d->pullRequestRadio->isChecked() ? Destination::PullRequest : Destination::Agent;
}

void SendReviewDialog::setDestination(Destination destination)
{
    if (destination == Destination::Agent)
        d->agentRadio->setChecked(true);
    else
        d->pullRequestRadio->setChecked(true);
}

int SendReviewDialog::pullRequestNumber() const
{
    return d->pullRequestSpin->value();
}

void SendReviewDialog::setPullRequestNumber(int number)
{
    d->pullRequestSpin->setValue(number);
}

QString SendReviewDialog::previewText() const
{
    if (destination() == Destination::Agent)
        return d->session->agentPrompt(d->paneId);

    QStringList lines;
    for (const PullRequestComment& c : d->session->pullRequestComments(d->paneId))
        lines.append(c.path + QLatin1Char(':') + QString::number(c.line) + QStringLiteral("  ") + c.body);
    return lines.join(QLatin1Char('\n'));
}

bool SendReviewDialog::canSend() const
{
    if (d->session->count(d->paneId) == 0)
        return false;
    if (destination() == Destination::Agent)
        return !d->agentBlocked;
    return pullRequestNumber() > 0;
}

}
