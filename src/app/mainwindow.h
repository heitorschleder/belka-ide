#pragma once

#include "git/worktreescanner.h"
#include "herdr/herdrtypes.h"

#include <QHash>
#include <QMainWindow>

class QLabel;
class QStackedWidget;
class QTimer;
class QToolButton;

namespace belka::herdr {
class HerdrClient;
}

namespace belka::review {
class CommentPopover;
class ReviewSender;
class ReviewSession;
}

namespace belka::app {

class ConsoleView;
class GitToolView;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class Tool { Console, Git, Channel };

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void showTool(Tool tool);

private:
    QWidget* buildTopBar();
    QWidget* buildToolRail();
    QWidget* buildPlaceholder(const QString& title, const QString& subtitle);
    void buildStatusBar();
    void connectHerdr();
    void connectReview();

    void onSnapshotChanged();
    void onScanFinished(const QList<git::WorktreeInfo>& results);
    void requestScan();
    void updateTopBar();
    void updateGitTargets();
    void updatePendingCount();
    void selectFirstAgentWith(herdr::AgentStatus status);
    void sendReview(const QString& paneId);
    QString agentName(const QString& paneId) const;

    herdr::HerdrClient* m_herdr = nullptr;
    git::WorktreeScanner* m_scanner = nullptr;
    QTimer* m_scanTimer = nullptr;
    QHash<QString, git::WorktreeInfo> m_worktrees;

    review::ReviewSession* m_review = nullptr;
    review::CommentPopover* m_popover = nullptr;
    review::ReviewSender* m_sender = nullptr;

    ConsoleView* m_console = nullptr;
    GitToolView* m_git = nullptr;
    QStackedWidget* m_tools = nullptr;
    QList<QToolButton*> m_toolButtons;
    QLabel* m_spaceLabel = nullptr;
    QLabel* m_branchLabel = nullptr;
    QToolButton* m_workingCounter = nullptr;
    QToolButton* m_blockedCounter = nullptr;
    QToolButton* m_doneCounter = nullptr;
    QLabel* m_connectionLabel = nullptr;
    QLabel* m_agentsLabel = nullptr;
    QLabel* m_worktreeLabel = nullptr;
};

}
