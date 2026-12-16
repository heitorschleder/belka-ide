#pragma once

#include "git/worktreescanner.h"
#include "herdr/herdrtypes.h"

#include <QHash>
#include <QMainWindow>
#include <QStringList>

#include <functional>

class QLabel;
class QStackedWidget;
class QTimer;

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
class ToolRail;
class TopBar;

QStringList renameSpaceArgs(const QString& workspaceId, const QString& name);
QStringList renameAgentArgs(const QString& paneId, const QString& name);

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class Tool { Console, Git, Channel };

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void showTool(Tool tool);

protected:
    void changeEvent(QEvent* event) override;

private:
    QWidget* buildPlaceholder(const QString& title, const QString& subtitle);
    void buildStatusBar();
    void connectHerdr();
    void connectReview();
    void connectChrome();
    void showSpaceMenu(const QPoint& globalPos);
    void showAbout();
    void createSpace();
    void renameSpace(const QString& workspaceId);
    void renameAgent(const QString& paneId);
    void runHerdrRename(const QStringList& args, const QString& doneMessage);
    void createAgent(const QString& workspaceId);
    void runHerdr(const QStringList& args,
                  const std::function<void(bool ok, const QByteArray& out, const QString& error)>& done);

    void onSnapshotChanged();
    void onScanFinished(const QList<git::WorktreeInfo>& results);
    void requestScan();
    void updateTopBar();
    void updateGitTargets();
    void updatePendingCount();
    void showCounterMenu(herdr::AgentStatus status);
    void sendReview(const QString& paneId);
    QString agentName(const QString& paneId) const;

    herdr::HerdrClient* m_herdr = nullptr;
    git::WorktreeScanner* m_scanner = nullptr;
    QTimer* m_scanTimer = nullptr;
    QHash<QString, git::WorktreeInfo> m_worktrees;
    QString m_pendingAgentPane;

    review::ReviewSession* m_review = nullptr;
    review::CommentPopover* m_popover = nullptr;
    review::ReviewSender* m_sender = nullptr;

    ConsoleView* m_console = nullptr;
    GitToolView* m_git = nullptr;
    QStackedWidget* m_tools = nullptr;
    TopBar* m_topBar = nullptr;
    ToolRail* m_rail = nullptr;
    QLabel* m_connectionLabel = nullptr;
    QLabel* m_agentsLabel = nullptr;
    QLabel* m_worktreeLabel = nullptr;
};

}
