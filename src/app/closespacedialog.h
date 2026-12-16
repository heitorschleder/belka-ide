#pragma once

#include "herdr/herdrtypes.h"

#include <QDialog>
#include <QList>
#include <QString>

namespace belka::app {

QString closeSpaceTerminalsHtml(const QList<herdr::Agent>& terminals);

class CloseSpaceDialog : public QDialog {
    Q_OBJECT

public:
    CloseSpaceDialog(const QString& spaceName, const QList<herdr::Agent>& terminals, QWidget* parent = nullptr);
};

}
