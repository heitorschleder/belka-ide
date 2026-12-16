#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;

namespace belka::app {

class NameDialog : public QDialog {
    Q_OBJECT

public:
    NameDialog(const QString& title, const QString& current, QWidget* parent = nullptr);

    QString name() const;

private:
    QLineEdit* m_edit = nullptr;
};

bool askName(QWidget* parent, const QString& title, const QString& current, QString& name);

}
