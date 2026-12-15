#pragma once

#include <QDialog>

namespace belka::app {

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget* parent = nullptr);
};

}
