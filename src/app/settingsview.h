#pragma once

#include <QWidget>
#include <QString>

class QLabel;
class QShowEvent;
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

class SettingsView : public QWidget {
    Q_OBJECT

public:
    explicit SettingsView(QWidget* parent = nullptr);
    SettingsView(backend::AgentBackend* backend, QWidget* parent);

    void showSection(int row);
    void refresh();

signals:
    void backRequested();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void build();
    QWidget* buildAppearancePage();
    QWidget* buildServerPage();
    QWidget* buildAgentsPage();
    QWidget* buildClaudeTab(QWidget* parent);
    void refreshClaudeStatus();
    void refreshServerStatus();
    void refreshMcpStatus();
    void addClaudeServer();
    void confirmShutdown();

    backend::AgentBackend* m_backend = nullptr;
    QPushButton* m_shutdown = nullptr;
    QPushButton* m_importButton = nullptr;
    QLabel* m_serverStatus = nullptr;
    QLabel* m_mcpLine = nullptr;
    QLabel* m_mcpMissing = nullptr;
    QLabel* m_claudeStatus = nullptr;
    QPushButton* m_configureClaude = nullptr;
    QPlainTextEdit* m_claudeOutput = nullptr;
    QListWidget* m_sections = nullptr;
    QStackedWidget* m_pages = nullptr;
    QLabel* m_sectionTitle = nullptr;
};

}
