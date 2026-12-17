#include "app/messagedialog.h"

#include "app/dialogframe.h"
#include "theme/theme.h"

#include <QColor>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <memory>

namespace belka::app {

namespace {

constexpr int kDetailMaximumHeight = 200;

QColor toneColor(DialogTone tone)
{
    switch (tone) {
    case DialogTone::Danger:
        return QColor(0xE0, 0x6C, 0x6C);
    case DialogTone::Warning:
        return theme::statusBlocked;
    case DialogTone::Neutral:
        break;
    }
    return {};
}

QFrame* toneStripe(const QColor& color)
{
    auto* stripe = new QFrame;
    stripe->setFixedWidth(4);
    stripe->setStyleSheet(QStringLiteral("background: %1; border-radius: 2px;").arg(color.name()));
    return stripe;
}

QLabel* wrappedLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

}

QDialog* makeConfirmDialog(QWidget* parent, const ConfirmRequest& request)
{
    auto* dialog = new QDialog(parent);
    dialog->setWindowTitle(request.title);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);

    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    if (const QColor color = toneColor(request.tone); color.isValid())
        body->addWidget(toneStripe(color));
    auto* texts = new QVBoxLayout;
    texts->setSpacing(6);
    texts->addWidget(wrappedLabel(request.text));
    if (!request.informative.isEmpty()) {
        auto* informative = wrappedLabel(request.informative);
        informative->setProperty("dim", true);
        texts->addWidget(informative);
    }
    body->addLayout(texts, 1);
    layout->addLayout(body);

    if (!request.detail.isEmpty()) {
        auto* detail = new QPlainTextEdit(request.detail);
        detail->setReadOnly(true);
        detail->setFont(theme::monoFont(9));
        detail->setMaximumHeight(kDetailMaximumHeight);
        layout->addWidget(detail);
    }

    const bool hasCancel = !request.cancelText.isEmpty();
    const bool cancelIsDefault = hasCancel && request.tone != DialogTone::Neutral;

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    footer->addStretch(1);
    auto* confirm = new QPushButton(request.confirmText, dialog);
    if (request.tone == DialogTone::Danger)
        confirm->setProperty("tone", QStringLiteral("danger"));
    else
        confirm->setObjectName(QStringLiteral("primary"));
    confirm->setDefault(!cancelIsDefault);
    QObject::connect(confirm, &QPushButton::clicked, dialog, &QDialog::accept);
    if (hasCancel) {
        auto* cancel = new QPushButton(request.cancelText, dialog);
        cancel->setDefault(cancelIsDefault);
        QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
        footer->addWidget(cancel);
    }
    footer->addWidget(confirm);
    layout->addLayout(footer);

    applyDialogFrame(dialog, DialogSizing::Content);
    return dialog;
}

bool askConfirmation(QWidget* parent, const ConfirmRequest& request)
{
    std::unique_ptr<QDialog> dialog(makeConfirmDialog(parent, request));
    return dialog->exec() == QDialog::Accepted;
}

void showNotice(QWidget* parent, const QString& title, const QString& text, DialogTone tone)
{
    ConfirmRequest request;
    request.title = title;
    request.text = text;
    request.confirmText = QStringLiteral("Fechar");
    request.cancelText.clear();
    request.tone = tone;
    std::unique_ptr<QDialog> dialog(makeConfirmDialog(parent, request));
    dialog->exec();
}

}
