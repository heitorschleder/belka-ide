#pragma once

#include "herdr/herdrtypes.h"

#include <QDialog>
#include <QStringList>

class QComboBox;
class QLineEdit;

namespace belka::app {

namespace newagent {

QStringList agentKinds();
QStringList tabCreateArgs(const QString& workspaceId, const QString& cwd, const QString& label);
QStringList agentStartArgs(const QString& name, const QString& kind, const QString& paneId);
QString paneIdFromTabCreate(const QByteArray& stdoutJson);
QString defaultFolder(const herdr::Snapshot& snapshot, const QString& workspaceId);

}

class NewAgentDialog : public QDialog {
    Q_OBJECT

public:
    NewAgentDialog(const QString& defaultFolder, QWidget* parent = nullptr);

    QString agentName() const;
    QString agentKind() const;
    QString folder() const;

private:
    QLineEdit* m_name = nullptr;
    QComboBox* m_kind = nullptr;
    QLineEdit* m_folder = nullptr;
};

}
