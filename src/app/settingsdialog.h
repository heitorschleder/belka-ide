#pragma once

#include <QDialog>
#include <QString>

class QListWidget;
class QPushButton;
class QStackedWidget;

namespace belka::backend {
class AgentBackend;
}

namespace belka::app {

namespace settings {

QString storedBackendKind();
void setStoredBackendKind(const QString& kind);
QString backendKind();

}

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    SettingsDialog(backend::AgentBackend* backend, QWidget* parent);

private:
    void build();
    QWidget* buildAppearancePage();
    QWidget* buildServerPage();
    void confirmShutdown();

    backend::AgentBackend* m_backend = nullptr;
    QPushButton* m_shutdown = nullptr;
    QListWidget* m_sections = nullptr;
    QStackedWidget* m_pages = nullptr;
};

}
