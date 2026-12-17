#pragma once

#include <QDialog>

class QLineEdit;

namespace belka::app {

class NewSpaceDialog : public QDialog {
    Q_OBJECT

public:
    explicit NewSpaceDialog(const QString& defaultFolder, QWidget* parent = nullptr);

    QString spaceName() const;
    QString folder() const;

private:
    QLineEdit* m_name = nullptr;
    QLineEdit* m_folder = nullptr;
};

}
