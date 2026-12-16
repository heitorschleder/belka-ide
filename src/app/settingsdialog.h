#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QListWidget;
class QPlainTextEdit;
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
    QWidget* buildAgentsPage();
    QWidget* buildClaudeTab(QWidget* parent);
    void refreshClaudeStatus();
    void addClaudeServer();
    void confirmShutdown();

    backend::AgentBackend* m_backend = nullptr;
    QPushButton* m_shutdown = nullptr;
    QLabel* m_claudeStatus = nullptr;
    QPushButton* m_configureClaude = nullptr;
    QPlainTextEdit* m_claudeOutput = nullptr;
    QListWidget* m_sections = nullptr;
    QStackedWidget* m_pages = nullptr;
};

}
