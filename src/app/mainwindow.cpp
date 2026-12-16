#include "mainwindow.h"

#include "activityview.h"
#include "closespacedialog.h"
#include "boardview.h"
#include "consoleview.h"
#include "frameless.h"
#include "icons.h"
#include "settingsview.h"
#include "toolrail.h"
#include "topbar.h"
#include "gittoolview.h"
#include "dialogframe.h"
#include "namedialog.h"
#include "newagentdialog.h"
#include "spaceconfigdialog.h"
#include "theme.h"

#include "backend/belkabackend.h"
#include "backend/herdrbackend.h"
#include "protocol/protocol.h"
#include "review/commentpopover.h"
#include "review/reviewsender.h"
#include "review/reviewsession.h"
#include "review/sendreviewdialog.h"

#include <QApplication>
#include <QCursor>
#include <QDialog>
#include <QMessageBox>
#include <QDir>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QEvent>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QMenu>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

namespace belka::app {

namespace {

constexpr int kScanIntervalMs = 15000;
constexpr int kBackgroundScanMs = 60000;
constexpr int kStatusMessageMs = 8000;
constexpr int kBulletSize = 10;

QString hex(const QColor& color)
{
    return color.name(QColor::HexRgb);
}

QString workspaceLabel(const herdr::Snapshot& snapshot, const QString& workspaceId)
{
    for (const herdr::Workspace& workspace : snapshot.workspaces) {
        if (workspace.id == workspaceId)
            return workspace.label;
    }
    return workspaceId;
}

QColor counterColor(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working: return theme::statusWorking;
    case herdr::AgentStatus::Blocked: return theme::statusBlocked;
    case herdr::AgentStatus::Done: return theme::statusDone;
    default: return theme::statusIdle;
    }
}

QIcon bulletIcon(const QColor& color)
{
    QPixmap pixmap(kBulletSize, kBulletSize);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(0, 0, kBulletSize, kBulletSize);
    return QIcon(pixmap);
}

QString appStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QWidget#central { background: #26282C; }
        QLabel { color: %1; }
        QLabel[dim="true"] { color: %2; }
        QStatusBar { background: #26282C; color: %2; border: none; }
        QStatusBar QLabel { color: %2; padding: 0 8px; }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
        QScrollBar::handle { background: #4E5157; border-radius: 4px; min-height: 24px; min-width: 24px; }
        QScrollBar::handle:hover { background: #5F636B; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
        QAbstractScrollArea::corner { background: transparent; }
    )")
        .arg(hex(theme::text), hex(theme::textDim));
}

QLabel* makeLabel(const QString& text, bool dim = false)
{
    auto* label = new QLabel(text);
    if (dim)
        label->setProperty("dim", true);
    return label;
}

}

backend::AgentBackend* createBackend(const QString& kind, QObject* parent)
{
    if (kind == QLatin1String("belka"))
        return new backend::BelkaBackend(parent);
    return new backend::HerdrBackend(parent);
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Belka IDE"));
    setWindowIcon(icons::appIcon());
    setWindowFlag(Qt::FramelessWindowHint);
    new FramelessResizer(this);
    resize(1400, 900);
    setFont(theme::uiFont());
    setStyleSheet(appStyleSheet());
    qApp->setStyleSheet(QStringLiteral("QToolTip { background: #2B2D30; color: %1; border: 1px solid #43454A; padding: 4px 8px; }")
                            .arg(hex(theme::text)));

    m_backend = createBackend(settings::backendKind(), this);
    m_serverStarting = m_backend->name() == QLatin1String("belka");
    m_scanner = new git::WorktreeScanner(this);
    m_review = new review::ReviewSession(this);
    m_sender = new review::ReviewSender(this);
    m_sender->setBackend(m_backend);

    auto* central = new QWidget;
    central->setObjectName(QStringLiteral("central"));
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    m_topBar = new TopBar;
    outer->addWidget(m_topBar);

    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    m_rail = new ToolRail;
    body->addWidget(m_rail);

    m_console = new ConsoleView;
    m_console->setAttachEnabled(qEnvironmentVariableIsEmpty("BELKA_NO_ATTACH"));
    m_console->setBackend(m_backend);
    m_git = new GitToolView;
    m_tools = new QStackedWidget;
    m_tools->addWidget(m_console);
    m_tools->addWidget(m_git);
    m_activity = new ActivityView;
    m_activity->setBackend(m_backend);
    m_activity->setSnapshot(m_backend->snapshot());
    m_tools->addWidget(m_activity);
    m_board = new BoardView;
    m_board->setBackend(m_backend);
    m_board->setSnapshot(m_backend->snapshot());
    m_tools->addWidget(m_board);
    m_settings = new SettingsView(m_backend, nullptr);
    m_tools->addWidget(m_settings);
    body->addWidget(m_tools, 1);
    body->setContentsMargins(0, 0, theme::islandGap, 0);
    outer->addLayout(body, 1);

    setCentralWidget(central);
    buildStatusBar();
    m_popover = new review::CommentPopover(this);

    connectHerdr();
    connectReview();
    connectChrome();
    updateTopBar();
    showTool(Tool::Console);

    m_scanTimer = new QTimer(this);
    m_scanTimer->setInterval(kScanIntervalMs);
    connect(m_scanTimer, &QTimer::timeout, this, &MainWindow::requestScan);
    m_scanTimer->start();
    m_backend->start();
}

MainWindow::~MainWindow() = default;

void MainWindow::showTool(Tool tool)
{
    if (tool == Tool::Settings && m_tool != Tool::Settings)
        m_toolBeforeSettings = m_tool;
    m_tool = tool;
    const int index = static_cast<int>(tool);
    m_tools->setCurrentIndex(index);
    m_rail->setCurrent(static_cast<ToolRail::Tool>(index));
    m_activity->setActive(tool == Tool::Activity);
    m_board->setActive(tool == Tool::Board);
}

QString MainWindow::connectionText(bool connected) const
{
    if (m_backend->name() != QLatin1String("belka")) {
        return connected ? QStringLiteral("herdr · socket conectado") : QStringLiteral("herdr · desconectado");
    }
    if (connected)
        return QStringLiteral("servidor Belka · conectado");
    return m_serverStarting ? QStringLiteral("servidor Belka · iniciando…")
                            : QStringLiteral("servidor Belka · desconectado");
}

void MainWindow::connectHerdr()
{
    const bool belka = m_backend->name() == QLatin1String("belka");
    const auto applyHerdrState = [this, belka](bool connected) {
        if (belka || connected) {
            m_console->setHerdrState(ConsoleView::HerdrState::Connected);
            return;
        }
        const bool installed = !QStandardPaths::findExecutable(QStringLiteral("herdr")).isEmpty();
        m_console->setHerdrState(installed ? ConsoleView::HerdrState::NotRunning
                                           : ConsoleView::HerdrState::NotInstalled);
    };
    connect(m_backend, &backend::AgentBackend::connectedChanged, this, [this, applyHerdrState](bool connected) {
        m_serverStarting = false;
        m_connectionLabel->setText(connectionText(connected));
        applyHerdrState(connected);
    });
    applyHerdrState(false);
    connect(m_backend, &backend::AgentBackend::snapshotChanged, this, &MainWindow::onSnapshotChanged);
    connect(m_backend, &backend::AgentBackend::agentStatusChanged, this,
            [this](const QString& paneId, herdr::AgentStatus status) {
                m_console->setAgentStatus(paneId, status);
                updateTopBar();
            });
    connect(m_backend, &backend::AgentBackend::errorOccurred, this, [this](const QString& message) {
        m_serverStarting = false;
        m_connectionLabel->setText(connectionText(m_backend->isConnected()));
        showStatus(m_backend->name() + QStringLiteral(": ") + message, kStatusMessageMs);
    });

    connect(m_backend, &backend::AgentBackend::serverOutdated, this, [this](const QString& detail) {
        showStatus(detail, kStatusMessageMs);
        auto* belka = qobject_cast<backend::BelkaBackend*>(m_backend);
        if (!belka || m_outdatedAsked)
            return;
        m_outdatedAsked = true;
        QMessageBox box(QMessageBox::Warning, QStringLiteral("Servidor desatualizado"), detail, QMessageBox::NoButton, this);
        auto* restart = box.addButton(QStringLiteral("Reiniciar servidor"), QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("Agora não"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == restart)
            belka->restartServer();
    });

    connect(m_scanner, &git::WorktreeScanner::finished, this, &MainWindow::onScanFinished);

    connect(m_console, &ConsoleView::currentWorkspaceChanged, this, [this] {
        updateTopBar();
        requestScan();
        updateGitTargets();
    });
    connect(m_console, &ConsoleView::currentAgentChanged, this, [this] { updateTopBar(); });
    connect(m_console, &ConsoleView::currentWorkspaceChanged, this, [this] {
        m_board->selectSpace(m_console->currentWorkspaceId());
        m_activity->selectSpace(m_console->currentWorkspaceId());
    });
    connect(m_activity, &ActivityView::attentionChanged, this, [this](bool attention) {
        m_rail->setDot(ToolRail::Tool::Activity, attention, theme::statusDone);
    });
    connect(m_activity, &ActivityView::countChanged, this, [this](int count) {
        m_rail->setBadge(ToolRail::Tool::Activity, count, theme::accent);
    });
    connect(m_activity, &ActivityView::statusMessage, this, [this](const QString& message) {
        showStatus(message);
    });
    connect(m_activity, &ActivityView::agentActivityDone, this, [this](const QString& message) {
        showStatus(message, kStatusMessageMs);
    });
    connect(m_activity, &ActivityView::terminalRequested, this, [this](const QString& paneId) {
        m_console->selectAgent(paneId);
        showTool(Tool::Console);
    });
    connect(m_activity, &ActivityView::reviewRequested, this, [this](const QString& paneId) {
        updateGitTargets();
        showTool(Tool::Git);
        m_git->showTarget(paneId);
    });
    connect(m_board, &BoardView::attentionChanged, this, [this](bool attention) {
        m_rail->setDot(ToolRail::Tool::Board, attention, theme::statusDone);
    });
    connect(m_board, &BoardView::statusMessage, this, [this](const QString& message) {
        showStatus(message);
    });
    connect(m_board, &BoardView::agentNoteDone, this, [this](const QString& message) {
        showStatus(message, kStatusMessageMs);
    });
    connect(m_board, &BoardView::worktreeRequested, this, [this](const QString&) { showTool(Tool::Git); });
    connect(m_board, &BoardView::terminalRequested, this, [this](const QString& paneId) {
        m_console->selectAgent(paneId);
        showTool(Tool::Console);
    });
    connect(m_console, &ConsoleView::reviewRequested, this, [this](const QString& paneId) {
        updateGitTargets();
        showTool(Tool::Git);
        m_git->showTarget(paneId);
    });
    connect(m_activity, &ActivityView::agentCountsChanged, m_console, &ConsoleView::setActivityCounts);
    connect(m_console, &ConsoleView::activitiesRequested, this, [this](const QString& paneId) {
        showTool(Tool::Activity);
        m_activity->focusAgent(paneId);
    });
}

void MainWindow::connectReview()
{
    connect(m_git, &GitToolView::commentRequested, this,
            [this](const QString& file, int line, const QString& lineText, const QPoint& globalPos) {
                m_popover->open(file, line, lineText, globalPos);
            });
    connect(m_popover, &review::CommentPopover::submitted, this,
            [this](const QString& file, int line, const QString& lineText, const QString& body) {
                m_review->add(m_git->currentPaneId(), file, line, lineText, body);
            });
    connect(m_review, &review::ReviewSession::changed, this, &MainWindow::updatePendingCount);
    connect(m_git, &GitToolView::currentTargetChanged, this, &MainWindow::updatePendingCount);
    connect(m_git, &GitToolView::sendReviewRequested, this, &MainWindow::sendReview);
    connect(m_git, &GitToolView::approveRequested, this, [this](const QString& paneId) {
        showStatus(QStringLiteral("Revisão de %1 aprovada").arg(agentName(paneId)), kStatusMessageMs);
    });
    connect(m_sender, &review::ReviewSender::finished, this,
            [this](bool, const QString& message) { showStatus(message, kStatusMessageMs); });
}

void MainWindow::onSnapshotChanged()
{
    m_console->setSnapshot(m_backend->snapshot());
    m_board->setSnapshot(m_backend->snapshot());
    m_activity->setSnapshot(m_backend->snapshot());
    m_activity->selectSpace(m_console->currentWorkspaceId());
    updateTopBar();
    requestScan();
    if (!m_pendingAgentPane.isEmpty() && m_backend->snapshot().findAgent(m_pendingAgentPane)) {
        m_console->selectAgent(m_pendingAgentPane);
        m_pendingAgentPane.clear();
    }
}

void MainWindow::requestScan()
{
    requestDiscovery();
    scanWorktrees();
}

void MainWindow::requestDiscovery()
{
    constexpr int kDiscoveryIntervalMs = 5000;
    const QString workspaceId = m_console->currentWorkspaceId();
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    const herdr::Workspace* workspace = nullptr;
    for (const herdr::Workspace& candidate : snapshot.workspaces) {
        if (candidate.id == workspaceId)
            workspace = &candidate;
    }
    if (!workspace || workspace->cwd.isEmpty()) {
        m_discovered.clear();
        m_discoveredWorkspace = workspaceId;
        return;
    }
    if (m_discovering)
        return;
    const bool fresh = workspaceId == m_discoveredWorkspace && !m_discoveryStale && m_discoveredAt.isValid()
                       && m_discoveredAt.elapsed() < kDiscoveryIntervalMs;
    if (fresh)
        return;
    m_discovering = true;
    m_discoveryStale = false;

    auto* watcher = new QFutureWatcher<QList<git::DiscoveredWorktree>>(this);
    connect(watcher, &QFutureWatcher<QList<git::DiscoveredWorktree>>::finished, this,
            [this, watcher, workspaceId] {
                m_discovering = false;
                m_discovered = watcher->result();
                m_discoveredWorkspace = workspaceId;
                m_discoveredAt.restart();
                watcher->deleteLater();
                scanWorktrees();
                if (workspaceId != m_console->currentWorkspaceId())
                    requestDiscovery();
            });
    const QString spaceCwd = workspace->cwd;
    const QStringList patterns = workspace->worktreePatterns;
    watcher->setFuture(QtConcurrent::run([spaceCwd, patterns] {
        return git::discoverWorktrees(spaceCwd, patterns);
    }));
}

bool MainWindow::isScanDue(const QString& key, bool visible) const
{
    const auto it = m_scannedAt.constFind(key);
    if (it == m_scannedAt.constEnd() || !it->isValid())
        return true;
    return it->elapsed() >= (visible ? kScanIntervalMs : kBackgroundScanMs);
}

void MainWindow::scanWorktrees()
{
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    const QString workspaceId = m_console->currentWorkspaceId();
    QList<git::ScanRequest> requests;
    m_scanKeys.clear();
    for (const herdr::Agent& agent : snapshot.agents) {
        m_scanKeys.insert(agent.paneId);
        if (isScanDue(agent.paneId, agent.workspaceId == workspaceId))
            requests.append({agent.paneId, agent.cwd});
    }
    for (const git::DiscoveredWorktree& worktree : std::as_const(m_discovered)) {
        const QString key = worktreeKey(worktree.path);
        if (key != worktree.path)
            continue;
        m_scanKeys.insert(key);
        if (isScanDue(key, true))
            requests.append({key, worktree.path});
    }
    if (requests.isEmpty())
        updateGitTargets();
    else
        m_scanner->scan(requests);
}

QString MainWindow::worktreeKey(const QString& path) const
{
    for (const herdr::Agent& agent : m_backend->snapshot().agents) {
        if (agent.cwd == path || QFileInfo(agent.cwd).canonicalFilePath() == path)
            return agent.paneId;
    }
    return path;
}

void MainWindow::onScanFinished(const QList<git::WorktreeInfo>& results)
{
    for (const git::WorktreeInfo& info : results) {
        m_worktrees.insert(info.paneId, info);
        m_scannedAt[info.paneId].restart();
    }
    for (auto it = m_worktrees.begin(); it != m_worktrees.end();) {
        if (m_scanKeys.contains(it.key())) {
            ++it;
        } else {
            m_scannedAt.remove(it.key());
            it = m_worktrees.erase(it);
        }
    }
    QHash<QString, int> counts;
    QHash<QString, QString> branches;
    QHash<QString, WorktreeState> worktrees;
    for (auto it = m_worktrees.constBegin(); it != m_worktrees.constEnd(); ++it) {
        const git::WorktreeInfo& info = it.value();
        if (!info.error.isEmpty())
            continue;
        counts.insert(it.key(), info.changedFiles);
        branches.insert(it.key(), info.branch);
        worktrees.insert(it.key(), WorktreeState{info.worktree, info.branch, info.changedFiles});
    }
    m_console->setChangeCounts(counts);
    m_console->setBranches(branches);
    m_activity->setWorktrees(worktrees);
    updateTopBar();
    updateGitTargets();
}

void MainWindow::updateGitTargets()
{
    const QString workspaceId = m_console->currentWorkspaceId();
    const bool discoveredHere = m_discoveredWorkspace == workspaceId;
    QList<ReviewTarget> targets;
    QSet<QString> listed;
    const auto add = [&](const QString& key, const QString& name) {
        const auto it = m_worktrees.constFind(key);
        if (it == m_worktrees.constEnd() || !it->error.isEmpty() || listed.contains(key))
            return;
        listed.insert(key);
        targets.append({key, name, it->worktree, it->baseRef, it->branch, it->changedFiles});
    };
    if (discoveredHere) {
        for (const git::DiscoveredWorktree& worktree : std::as_const(m_discovered)) {
            const QString parent = QFileInfo(worktree.path).dir().dirName();
            add(worktreeKey(worktree.path), parent.isEmpty() ? worktree.repoName
                                                              : parent + QStringLiteral(" / ") + worktree.repoName);
        }
    }
    for (const herdr::Agent& agent : m_backend->snapshot().agents) {
        if (agent.workspaceId != workspaceId)
            continue;
        const auto it = m_worktrees.constFind(agent.paneId);
        if (it != m_worktrees.constEnd() && it->changedFiles > 0)
            add(agent.paneId, agent.title);
    }
    std::stable_sort(targets.begin(), targets.end(), [](const ReviewTarget& a, const ReviewTarget& b) {
        return (a.changedFiles > 0) > (b.changedFiles > 0);
    });
    m_git->setTargets(targets);
    const auto withChanges = std::count_if(targets.cbegin(), targets.cend(),
                                           [](const ReviewTarget& target) { return target.changedFiles > 0; });
    m_rail->setBadge(ToolRail::Tool::Git, static_cast<int>(withChanges), theme::accent);
}

void MainWindow::updatePendingCount()
{
    m_git->setPendingCommentCount(m_review->count(m_git->currentPaneId()));
}

void MainWindow::updateTopBar()
{
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    int working = 0;
    int blocked = 0;
    int done = 0;
    int idle = 0;
    for (const herdr::Agent& agent : snapshot.agents) {
        switch (agent.status) {
        case herdr::AgentStatus::Working: ++working; break;
        case herdr::AgentStatus::Blocked: ++blocked; break;
        case herdr::AgentStatus::Done: ++done; break;
        default: ++idle; break;
        }
    }
    m_topBar->setCounts(working, blocked, done);
    m_rail->setBadge(ToolRail::Tool::Console, blocked, theme::statusBlocked);
    m_agentsLabel->setText(QStringLiteral("%1 trabalhando · %2 bloqueados · %3 concluídos · %4 ociosos")
                               .arg(working).arg(blocked).arg(done).arg(idle));

    QString spaceText = QStringLiteral("sem space");
    for (const herdr::Workspace& workspace : snapshot.workspaces) {
        if (workspace.id == m_console->currentWorkspaceId())
            spaceText = workspace.label;
    }
    m_topBar->setSpaceName(spaceText);

    const auto it = m_worktrees.constFind(m_console->currentPaneId());
    const bool known = it != m_worktrees.constEnd() && it->error.isEmpty();
    m_topBar->setBranch(known ? it->branch : QString());
    m_worktreeLabel->setText(known ? it->worktree : QStringLiteral("nenhuma worktree"));
}

void MainWindow::showCounterMenu(herdr::AgentStatus status)
{
    struct Entry {
        QString workspaceId;
        QString space;
        QString paneId;
        QString title;
    };
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    QList<Entry> entries;
    for (const herdr::Agent& agent : snapshot.agents) {
        if (agent.status == status)
            entries.append({agent.workspaceId, workspaceLabel(snapshot, agent.workspaceId), agent.paneId, agent.title});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.space != b.space)
            return a.space < b.space;
        return a.title < b.title;
    });

    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral(
        "QMenu { background: #2B2D30; color: #DFE1E5; border: 1px solid #43454A; padding: 4px; }"
        "QMenu::item { padding: 4px 16px 4px 8px; border-radius: 4px; }"
        "QMenu::item:selected { background: #2A4371; }"
        "QMenu::item:disabled { color: #7F8691; background: transparent; }"));
    if (entries.isEmpty()) {
        menu.addAction(QStringLiteral("Nenhum agente"))->setEnabled(false);
    }
    const QIcon bullet = bulletIcon(counterColor(status));
    for (const Entry& entry : entries) {
        QAction* action = menu.addAction(bullet, entry.space + QStringLiteral(" · ") + entry.title);
        const QString workspaceId = entry.workspaceId;
        const QString paneId = entry.paneId;
        connect(action, &QAction::triggered, this, [this, workspaceId, paneId] {
            showTool(Tool::Console);
            m_console->selectWorkspace(workspaceId);
            m_console->selectAgent(paneId);
        });
    }
    menu.exec(QCursor::pos());
}

void MainWindow::sendReview(const QString& paneId)
{
    if (m_review->count(paneId) == 0)
        return;
    const QString worktree = m_worktrees.value(paneId).worktree;
    QList<review::AgentChoice> choices;
    const QString workspaceId = m_console->currentWorkspaceId();
    for (const herdr::Agent& agent : m_backend->snapshot().agents) {
        if (agent.workspaceId == workspaceId)
            choices.append({agent.paneId, agent.title, agent.cwd, agent.status == herdr::AgentStatus::Blocked});
    }
    review::SendReviewDialog dialog(*m_review, paneId, choices, worktree, this);
    applyDialogFrame(&dialog, DialogSizing::Resizable, QStringLiteral("send-review"));
    if (dialog.exec() != QDialog::Accepted || !dialog.canSend())
        return;

    auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(m_sender, &review::ReviewSender::finished, this, [this, paneId, connection](bool ok, const QString&) {
        disconnect(*connection);
        if (ok)
            m_review->clear(paneId);
    });

    if (dialog.destination() == review::SendReviewDialog::Destination::Agent) {
        const QString agentPane = dialog.selectedAgentPaneId();
        m_sender->sendToAgent(agentPane, dialog.agentPromptText(), worktree);
        showTool(Tool::Console);
        m_console->selectAgent(agentPane);
    } else {
        m_sender->sendToPullRequest(dialog.pullRequestNumber(), m_review->pullRequestComments(paneId), worktree);
    }
}

QString MainWindow::agentName(const QString& paneId) const
{
    const herdr::Agent* agent = m_backend->snapshot().findAgent(paneId);
    return agent ? agent->title : paneId;
}

void MainWindow::connectChrome()
{
    connect(m_rail, &ToolRail::toolSelected, this, [this](ToolRail::Tool tool) { showTool(static_cast<Tool>(tool)); });
    connect(m_topBar, &TopBar::aboutRequested, this, &MainWindow::showAbout);
    connect(m_topBar, &TopBar::spaceMenuRequested, this, &MainWindow::showSpaceMenu);
    connect(m_topBar, &TopBar::counterClicked, this, [this](int status) {
        static const herdr::AgentStatus statuses[] = {herdr::AgentStatus::Working, herdr::AgentStatus::Blocked,
                                                       herdr::AgentStatus::Done};
        if (status >= 0 && status < 3)
            showCounterMenu(statuses[status]);
    });
    connect(m_topBar, &TopBar::minimizeRequested, this, &QWidget::showMinimized);
    connect(m_topBar, &TopBar::maximizeToggled, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    connect(m_topBar, &TopBar::closeRequested, this, &QWidget::close);
    connect(m_settings, &SettingsView::backRequested, this, [this] { showTool(m_toolBeforeSettings); });
    connect(m_git, &GitToolView::backToConsoleRequested, this, [this](const QString& paneId) {
        showTool(Tool::Console);
        if (!paneId.isEmpty())
            m_console->selectAgent(paneId);
    });
    connect(m_console, &ConsoleView::newSpaceRequested, this, &MainWindow::createSpace);
    connect(m_console, &ConsoleView::newAgentRequested, this, &MainWindow::createAgent);
    connect(m_console, &ConsoleView::renameSpaceRequested, this, &MainWindow::renameSpace);
    connect(m_console, &ConsoleView::closeSpaceRequested, this, &MainWindow::closeSpace);
    connect(m_console, &ConsoleView::renameAgentRequested, this, &MainWindow::renameAgent);
    connect(m_console, &ConsoleView::configureSpaceRequested, this, &MainWindow::configureSpace);
}

void MainWindow::renameSpace(const QString& workspaceId)
{
    QString current;
    for (const herdr::Workspace& workspace : m_backend->snapshot().workspaces) {
        if (workspace.id == workspaceId) {
            current = workspace.label;
            break;
        }
    }
    QString name;
    if (!askName(this, QStringLiteral("Renomear space"), current, name) || name.isEmpty() || name == current)
        return;
    m_backend->renameSpace(workspaceId, name, [this](bool ok, const QString&, const QString& error) {
        showStatus(ok ? QStringLiteral("Space renomeado")
                                    : QStringLiteral("Falha ao renomear: %1").arg(error),
                                 kStatusMessageMs);
    });
}

void MainWindow::closeSpace(const QString& workspaceId)
{
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    QString name = workspaceId;
    for (const herdr::Workspace& workspace : snapshot.workspaces) {
        if (workspace.id == workspaceId) {
            name = workspace.label;
            break;
        }
    }
    QList<herdr::Agent> terminals;
    for (const herdr::Agent& agent : snapshot.agents) {
        if (agent.workspaceId == workspaceId)
            terminals.append(agent);
    }
    m_backend->listNotes(workspaceId, [this, workspaceId, name, terminals](bool ok, const QList<protocol::Note>& notes,
                                                                          const QString&) {
        const int noteCount = ok ? notes.size() : 0;
        QTimer::singleShot(0, this, [this, workspaceId, name, terminals, noteCount] {
            CloseSpaceDialog dialog(name, terminals, noteCount, this);
            if (dialog.exec() != QDialog::Accepted)
                return;
            m_backend->closeSpace(workspaceId, [this, name](bool closed, const QString&, const QString& error) {
                showStatus(closed ? QStringLiteral("Space %1 fechado").arg(name)
                                                : QStringLiteral("Falha ao fechar o space: %1").arg(error),
                                         kStatusMessageMs);
            });
        });
    });
}

void MainWindow::renameAgent(const QString& paneId)
{
    const herdr::Agent* agent = m_backend->snapshot().findAgent(paneId);
    const QString current = agent ? agent->title : QString();
    QString name;
    if (!askName(this, QStringLiteral("Renomear agente"), current, name) || name.isEmpty() || name == current)
        return;
    m_backend->renameTerminal(paneId, name, [this](bool ok, const QString&, const QString& error) {
        showStatus(ok ? QStringLiteral("Agente renomeado")
                                    : QStringLiteral("Falha ao renomear: %1").arg(error),
                                 kStatusMessageMs);
    });
}

void MainWindow::createSpace()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Novo space"));
    auto* form = new QFormLayout(&dialog);
    auto* label = new QLineEdit;
    label->setPlaceholderText(QStringLiteral("Nome do space"));
    auto* folder = new QLineEdit(QDir::homePath());
    auto* browse = new QPushButton(QStringLiteral("Escolher…"));
    connect(browse, &QPushButton::clicked, &dialog, [&dialog, folder] {
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("Pasta do space"), folder->text());
        if (!dir.isEmpty())
            folder->setText(dir);
    });
    auto* folderRow = new QHBoxLayout;
    folderRow->addWidget(folder, 1);
    folderRow->addWidget(browse);
    form->addRow(QStringLiteral("Nome"), label);
    form->addRow(QStringLiteral("Pasta"), folderRow);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Criar"));
    buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("primary"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    applyDialogFrame(&dialog, DialogSizing::Content);
    if (dialog.exec() != QDialog::Accepted || label->text().trimmed().isEmpty())
        return;

    m_backend->createSpace(label->text().trimmed(), folder->text(),
                           [this](bool ok, const QString& id, const QString& error) {
        if (ok)
            m_console->selectWorkspace(id);
        showStatus(ok ? QStringLiteral("Space criado")
                      : QStringLiteral("Falha ao criar o space: %1").arg(error),
                   kStatusMessageMs);
    });
}

void MainWindow::createAgent(const QString& workspaceId)
{
    const herdr::Snapshot snapshot = m_backend->snapshot();
    NewAgentDialog dialog(newagent::defaultFolder(snapshot, workspaceId), this, m_backend->supportsPlainTerminals());
    if (dialog.exec() != QDialog::Accepted || dialog.folder().isEmpty())
        return;
    const bool plainTerminal = dialog.agentKind().isEmpty();
    if (dialog.agentName().isEmpty() && !plainTerminal)
        return;

    const QString name = dialog.agentName();
    const QString label = name.isEmpty() ? QStringLiteral("terminal") : name;
    showStatus(QStringLiteral("Criando %1…").arg(label));
    m_backend->createTerminal(workspaceId, name, dialog.folder(), dialog.agentKind(),
                              [this, label](bool ok, const QString& paneId, const QString& error) {
                                  if (ok) {
                                      m_pendingAgentPane = paneId;
                                      showStatus(QStringLiteral("%1 criado").arg(label), kStatusMessageMs);
                                  } else if (paneId.isEmpty()) {
                                      showStatus(QStringLiteral("Falha ao criar %1: %2").arg(label, error),
                                                               kStatusMessageMs);
                                  } else {
                                      showStatus(error, kStatusMessageMs);
                                  }
                              });
}

void MainWindow::configureSpace(const QString& workspaceId)
{
    const herdr::Snapshot& snapshot = m_backend->snapshot();
    const herdr::Workspace* workspace = nullptr;
    for (const herdr::Workspace& candidate : snapshot.workspaces) {
        if (candidate.id == workspaceId)
            workspace = &candidate;
    }
    if (!workspace)
        return;
    SpaceConfigDialog dialog(workspace->cwd, workspace->worktreePatterns, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_discoveryStale = true;
    m_backend->configureSpace(workspaceId, dialog.patterns(), [this](bool ok, const QString&, const QString& error) {
        showStatus(ok ? QStringLiteral("Padrões do space salvos")
                                    : QStringLiteral("Falha ao salvar os padrões: %1").arg(error),
                                 kStatusMessageMs);
    });
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange && m_topBar)
        m_topBar->setMaximized(isMaximized());
    QMainWindow::changeEvent(event);
}

void MainWindow::showSpaceMenu(const QPoint& globalPos)
{
    QMenu menu(this);
    const QString current = m_console->currentWorkspaceId();
    for (const herdr::Workspace& workspace : m_backend->snapshot().workspaces) {
        QAction* action = menu.addAction(workspace.label);
        action->setCheckable(true);
        action->setChecked(workspace.id == current);
        const QString id = workspace.id;
        connect(action, &QAction::triggered, this, [this, id] {
            showTool(Tool::Console);
            m_console->selectWorkspace(id);
        });
    }
    if (menu.isEmpty())
        menu.addAction(QStringLiteral("Nenhum space"))->setEnabled(false);
    menu.exec(globalPos);
}

void MainWindow::showAbout()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Sobre a Belka IDE"));
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(32, 28, 32, 24);
    layout->setSpacing(10);
    auto* logo = new QLabel;
    logo->setPixmap(icons::logoOrbita(168));
    logo->setAlignment(Qt::AlignCenter);
    layout->addWidget(logo);
    auto* name = new QLabel(QStringLiteral("<b style='font-size:16px'>Belka IDE</b>"));
    name->setAlignment(Qt::AlignCenter);
    layout->addWidget(name);
    auto* text = makeLabel(QStringLiteral("Agentes de código no herdr e revisão do diff de cada um.\nLicença MIT."), true);
    text->setAlignment(Qt::AlignCenter);
    layout->addWidget(text);
    applyDialogFrame(&dialog, DialogSizing::Content);
    dialog.exec();
}

void MainWindow::buildStatusBar()
{
    m_connectionLabel = new QLabel(connectionText(false));
    m_messageLabel = new QLabel;
    m_messageLabel->setObjectName(QStringLiteral("statusMessage"));
    m_agentsLabel = new QLabel;
    m_worktreeLabel = new QLabel(QStringLiteral("nenhuma worktree"));
    m_messageTimer = new QTimer(this);
    m_messageTimer->setSingleShot(true);
    connect(m_messageTimer, &QTimer::timeout, this, [this] { m_messageLabel->clear(); });
    statusBar()->addWidget(m_connectionLabel);
    statusBar()->addWidget(m_messageLabel);
    statusBar()->addWidget(m_agentsLabel);
    statusBar()->addPermanentWidget(m_worktreeLabel);
}

void MainWindow::showStatus(const QString& message, int timeoutMs)
{
    m_messageTimer->stop();
    m_messageLabel->setText(message);
    if (timeoutMs > 0)
        m_messageTimer->start(timeoutMs);
}

}
