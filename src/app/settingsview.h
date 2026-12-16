#pragma once

#include <QWidget>
#include <QString>

class QComboBox;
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
    void setSpaceFolder(const QString& folder);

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
    void refreshInstructions();
    QString instructionsPath() const;
    void installInstructions();
    void removeInstructions();
    void writeInstructions(const QString& path, const QString& content);
    bool confirmInstructions(const QString& question, const QString& path, const QString& preview);
    void chooseOtherInstructionsFile();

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
    QComboBox* m_instructionsTarget = nullptr;
    QLabel* m_instructionsState = nullptr;
    QPushButton* m_instructionsInstall = nullptr;
    QPushButton* m_instructionsRemove = nullptr;
    QString m_spaceFolder;
};

}
