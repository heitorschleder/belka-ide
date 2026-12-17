#pragma once

#include <QString>

class QDialog;
class QWidget;

namespace belka::app {

enum class DialogTone {
    Neutral,
    Warning,
    Danger,
};

struct ConfirmRequest {
    QString title;
    QString text;
    QString informative;
    QString detail;
    QString confirmText;
    QString cancelText = QStringLiteral("Cancelar");
    DialogTone tone = DialogTone::Neutral;
};

QDialog* makeConfirmDialog(QWidget* parent, const ConfirmRequest& request);
bool askConfirmation(QWidget* parent, const ConfirmRequest& request);
void showNotice(QWidget* parent, const QString& title, const QString& text, DialogTone tone = DialogTone::Neutral);

}
