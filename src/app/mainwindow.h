#pragma once

#include "git/worktreediscovery.h"
#include "git/worktreescanner.h"
#include "herdr/herdrtypes.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMainWindow>
#include <QSet>
#include <QStringList>

class QLabel;
class QStackedWidget;
class QTimer;

namespace belka::backend {
class AgentBackend;
}

namespace belka::review {
class CommentPopover;
class ReviewSender;
class ReviewSession;
}

namespace belka::app {

class ActivityView;
class BoardView;
class ConsoleView;
class GitToolView;
class SettingsView;
class ToolRail;
class TopBar;

backend::AgentBackend* createBackend(const QString& kind, QObject* parent);

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class Tool { Console, Git, Activity, Board, Settings };

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void showTool(Tool tool);
    void showStatus(const QString& message, int timeoutMs = 0);
    backend::AgentBackend* backend() const { return m_backend; }

protected:
    void changeEvent(QEvent* event) override;

private:
    void buildStatusBar();
    void connectHerdr();
    void connectReview();
    void connectChrome();
    void showSpaceMenu(const QPoint& globalPos);
    void showAbout();
    void createSpace();
    void renameSpace(const QString& workspaceId);
    void closeSpace(const QString& workspaceId);
    void renameAgent(const QString& paneId);
    void createAgent(const QString& workspaceId);
    void configureSpace(const QString& workspaceId);

    void onSnapshotChanged();
    void onScanFinished(const QList<git::WorktreeInfo>& results);
    void requestScan();
    void requestDiscovery();
    void scanWorktrees();
    bool isScanDue(const QString& key, bool visible) const;
    QString worktreeKey(const QString& path) const;
    void updateTopBar();
    void updateGitTargets();
    void updatePendingCount();
    void showCounterMenu(herdr::AgentStatus status);
    void sendReview(const QString& paneId);
    QString agentName(const QString& paneId) const;
    QString connectionText(bool connected) const;

    backend::AgentBackend* m_backend = nullptr;
    bool m_serverStarting = false;
    bool m_outdatedAsked = false;
    git::WorktreeScanner* m_scanner = nullptr;
    QTimer* m_scanTimer = nullptr;
    QHash<QString, git::WorktreeInfo> m_worktrees;
    QHash<QString, QElapsedTimer> m_scannedAt;
    QSet<QString> m_scanKeys;
    QList<git::DiscoveredWorktree> m_discovered;
    QString m_discoveredWorkspace;
    QElapsedTimer m_discoveredAt;
    bool m_discovering = false;
    bool m_discoveryStale = true;
    QString m_pendingAgentPane;

    review::ReviewSession* m_review = nullptr;
    review::CommentPopover* m_popover = nullptr;
    review::ReviewSender* m_sender = nullptr;

    ConsoleView* m_console = nullptr;
    ActivityView* m_activity = nullptr;
    BoardView* m_board = nullptr;
    GitToolView* m_git = nullptr;
    SettingsView* m_settings = nullptr;
    Tool m_tool = Tool::Console;
    Tool m_toolBeforeSettings = Tool::Console;
    QStackedWidget* m_tools = nullptr;
    TopBar* m_topBar = nullptr;
    ToolRail* m_rail = nullptr;
    QLabel* m_connectionLabel = nullptr;
    QLabel* m_messageLabel = nullptr;
    QLabel* m_agentsLabel = nullptr;
    QTimer* m_messageTimer = nullptr;
    QLabel* m_worktreeLabel = nullptr;
};

}
