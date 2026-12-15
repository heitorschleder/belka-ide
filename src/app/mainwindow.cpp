#include "mainwindow.h"

#include "consoleview.h"
#include "gittoolview.h"
#include "theme.h"

#include "herdr/herdrclient.h"
#include "review/commentpopover.h"
#include "review/reviewsender.h"
#include "review/reviewsession.h"
#include "review/sendreviewdialog.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <memory>

namespace belka::app {

namespace {

constexpr int kScanIntervalMs = 15000;
constexpr int kStatusMessageMs = 8000;

QString hex(const QColor& color)
{
    return color.name(QColor::HexRgb);
}

QString appStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QWidget#central { background: %1; }
        QWidget#topBar { background: %2; border-bottom: 1px solid #1A1B1E; }
        QWidget#toolRail { background: %2; border-right: 1px solid #1A1B1E; }
        QLabel { color: %3; }
        QLabel[dim="true"] { color: %4; }
        QLabel#appName { font-weight: 600; }
        QToolButton#toolButton { color: %4; border: none; border-radius: 6px; padding: 6px 2px; }
        QToolButton#toolButton:hover { background: #393B40; }
        QToolButton#toolButton:checked { background: %5; color: white; }
        QToolButton#counter { color: %3; border: none; border-radius: 4px; padding: 2px 6px; }
        QToolButton#counter:hover { background: #393B40; }
        QLineEdit#search { background: %1; color: %3; border: 1px solid #393B40; border-radius: 4px; padding: 3px 8px; }
        QStatusBar { background: %2; color: %4; border-top: 1px solid #1A1B1E; }
        QStatusBar QLabel { color: %4; padding: 0 8px; }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
        QScrollBar::handle { background: #4E5157; border-radius: 4px; min-height: 24px; min-width: 24px; }
        QScrollBar::handle:hover { background: #5F636B; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
        QAbstractScrollArea::corner { background: transparent; }
    )")
        .arg(hex(theme::editorBackground), hex(theme::panelBackground), hex(theme::text), hex(theme::textDim),
             hex(theme::accent));
}

QLabel* makeLabel(const QString& text, bool dim = false)
{
    auto* label = new QLabel(text);
    if (dim)
        label->setProperty("dim", true);
    return label;
}

QToolButton* makeCounter(const QString& tooltip)
{
    auto* button = new QToolButton;
    button->setObjectName(QStringLiteral("counter"));
    button->setToolTip(tooltip);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

void setCounter(QToolButton* button, const QColor& color, int count)
{
    button->setText(QStringLiteral("● %1").arg(count));
    button->setStyleSheet(QStringLiteral("color: %1;").arg(hex(count > 0 ? color : theme::textDim)));
}

}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Belka IDE"));
    resize(1400, 900);
    setFont(theme::uiFont());
    setStyleSheet(appStyleSheet());

    m_herdr = new herdr::HerdrClient(this);
    m_scanner = new git::WorktreeScanner(this);
    m_review = new review::ReviewSession(this);
    m_sender = new review::ReviewSender(this);

    auto* central = new QWidget;
    central->setObjectName(QStringLiteral("central"));
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(buildTopBar());

    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    body->addWidget(buildToolRail());

    m_console = new ConsoleView;
    m_console->setAttachEnabled(qEnvironmentVariableIsEmpty("BELKA_NO_ATTACH"));
    m_git = new GitToolView;
    m_tools = new QStackedWidget;
    m_tools->addWidget(m_console);
    m_tools->addWidget(m_git);
    m_tools->addWidget(buildPlaceholder(QStringLiteral("Canal"), QStringLiteral("Mensagens entre os agentes")));
    body->addWidget(m_tools, 1);
    outer->addLayout(body, 1);

    setCentralWidget(central);
    buildStatusBar();
    m_popover = new review::CommentPopover(this);

    connectHerdr();
    connectReview();
    updateTopBar();
    showTool(Tool::Console);

    m_scanTimer = new QTimer(this);
    m_scanTimer->setInterval(kScanIntervalMs);
    connect(m_scanTimer, &QTimer::timeout, this, &MainWindow::requestScan);
    m_scanTimer->start();
    m_herdr->start();
}

MainWindow::~MainWindow() = default;

void MainWindow::showTool(Tool tool)
{
    const int index = static_cast<int>(tool);
    m_tools->setCurrentIndex(index);
    if (index < m_toolButtons.size())
        m_toolButtons[index]->setChecked(true);
}

void MainWindow::connectHerdr()
{
    connect(m_herdr, &herdr::HerdrClient::connectedChanged, this, [this](bool connected) {
        m_connectionLabel->setText(connected ? QStringLiteral("herdr · socket conectado")
                                             : QStringLiteral("herdr · desconectado"));
    });
    connect(m_herdr, &herdr::HerdrClient::snapshotChanged, this, &MainWindow::onSnapshotChanged);
    connect(m_herdr, &herdr::HerdrClient::agentStatusChanged, this,
            [this](const QString& paneId, herdr::AgentStatus status) {
                m_console->setAgentStatus(paneId, status);
                updateTopBar();
            });
    connect(m_herdr, &herdr::HerdrClient::errorOccurred, this,
            [this](const QString& message) { statusBar()->showMessage(QStringLiteral("herdr: ") + message, kStatusMessageMs); });

    connect(m_scanner, &git::WorktreeScanner::finished, this, &MainWindow::onScanFinished);

    connect(m_console, &ConsoleView::currentWorkspaceChanged, this, [this] {
        updateTopBar();
        updateGitTargets();
    });
    connect(m_console, &ConsoleView::currentAgentChanged, this, [this] { updateTopBar(); });
    connect(m_console, &ConsoleView::reviewRequested, this, [this](const QString& paneId) {
        updateGitTargets();
        showTool(Tool::Git);
        m_git->showTarget(paneId);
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
        statusBar()->showMessage(QStringLiteral("Revisão de %1 aprovada").arg(agentName(paneId)), kStatusMessageMs);
    });
    connect(m_sender, &review::ReviewSender::finished, this,
            [this](bool, const QString& message) { statusBar()->showMessage(message, kStatusMessageMs); });
}

void MainWindow::onSnapshotChanged()
{
    m_console->setSnapshot(m_herdr->snapshot());
    updateTopBar();
    requestScan();
}

void MainWindow::requestScan()
{
    QList<git::ScanRequest> requests;
    for (const herdr::Agent& agent : m_herdr->snapshot().agents)
        requests.append({agent.paneId, agent.cwd});
    if (!requests.isEmpty())
        m_scanner->scan(requests);
}

void MainWindow::onScanFinished(const QList<git::WorktreeInfo>& results)
{
    m_worktrees.clear();
    QHash<QString, int> counts;
    QHash<QString, QString> branches;
    for (const git::WorktreeInfo& info : results) {
        m_worktrees.insert(info.paneId, info);
        if (!info.error.isEmpty())
            continue;
        counts.insert(info.paneId, info.changedFiles);
        branches.insert(info.paneId, info.branch);
    }
    m_console->setChangeCounts(counts);
    m_console->setBranches(branches);
    updateTopBar();
    updateGitTargets();
}

void MainWindow::updateGitTargets()
{
    const QString workspaceId = m_console->currentWorkspaceId();
    QList<ReviewTarget> targets;
    for (const herdr::Agent& agent : m_herdr->snapshot().agents) {
        if (agent.workspaceId != workspaceId)
            continue;
        const auto it = m_worktrees.constFind(agent.paneId);
        if (it == m_worktrees.constEnd() || !it->error.isEmpty() || it->changedFiles == 0)
            continue;
        targets.append({agent.paneId, agent.title, it->worktree, it->baseRef});
    }
    m_git->setTargets(targets);
    m_toolButtons[static_cast<int>(Tool::Git)]->setText(
        targets.isEmpty() ? QStringLiteral("Git") : QStringLiteral("Git (%1)").arg(targets.size()));
}

void MainWindow::updatePendingCount()
{
    m_git->setPendingCommentCount(m_review->count(m_git->currentPaneId()));
}

void MainWindow::updateTopBar()
{
    const herdr::Snapshot& snapshot = m_herdr->snapshot();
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
    setCounter(m_workingCounter, theme::statusWorking, working);
    setCounter(m_blockedCounter, theme::statusBlocked, blocked);
    setCounter(m_doneCounter, theme::statusDone, done);
    m_toolButtons[static_cast<int>(Tool::Console)]->setText(
        blocked > 0 ? QStringLiteral("Console (%1)").arg(blocked) : QStringLiteral("Console"));
    m_agentsLabel->setText(QStringLiteral("%1 trabalhando · %2 bloqueados · %3 concluídos · %4 ociosos")
                               .arg(working).arg(blocked).arg(done).arg(idle));

    QString spaceText = QStringLiteral("sem space");
    for (const herdr::Workspace& workspace : snapshot.workspaces) {
        if (workspace.id == m_console->currentWorkspaceId())
            spaceText = workspace.label;
    }
    m_spaceLabel->setText(spaceText);

    const auto it = m_worktrees.constFind(m_console->currentPaneId());
    const bool known = it != m_worktrees.constEnd() && it->error.isEmpty();
    m_branchLabel->setText(known ? it->branch : QStringLiteral("—"));
    m_worktreeLabel->setText(known ? it->worktree : QStringLiteral("nenhuma worktree"));
}

void MainWindow::selectFirstAgentWith(herdr::AgentStatus status)
{
    for (const herdr::Agent& agent : m_herdr->snapshot().agents) {
        if (agent.status == status) {
            showTool(Tool::Console);
            m_console->selectAgent(agent.paneId);
            return;
        }
    }
}

void MainWindow::sendReview(const QString& paneId)
{
    if (m_review->count(paneId) == 0)
        return;
    const herdr::Agent* agent = m_herdr->snapshot().findAgent(paneId);
    const bool blocked = agent && agent->status == herdr::AgentStatus::Blocked;
    review::SendReviewDialog dialog(*m_review, paneId, agentName(paneId), blocked, this);
    if (dialog.exec() != QDialog::Accepted || !dialog.canSend())
        return;

    const QString worktree = m_worktrees.value(paneId).worktree;
    auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(m_sender, &review::ReviewSender::finished, this, [this, paneId, connection](bool ok, const QString&) {
        disconnect(*connection);
        if (ok)
            m_review->clear(paneId);
    });

    if (dialog.destination() == review::SendReviewDialog::Destination::Agent) {
        m_sender->sendToAgent(paneId, m_review->agentPrompt(paneId), worktree);
        showTool(Tool::Console);
        m_console->selectAgent(paneId);
    } else {
        m_sender->sendToPullRequest(dialog.pullRequestNumber(), m_review->pullRequestComments(paneId), worktree);
    }
}

QString MainWindow::agentName(const QString& paneId) const
{
    const herdr::Agent* agent = m_herdr->snapshot().findAgent(paneId);
    return agent ? agent->title : paneId;
}

QWidget* MainWindow::buildTopBar()
{
    auto* bar = new QWidget;
    bar->setObjectName(QStringLiteral("topBar"));
    bar->setFixedHeight(38);
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(12, 0, 12, 0);
    layout->setSpacing(16);

    auto* name = makeLabel(QStringLiteral("Belka IDE"));
    name->setObjectName(QStringLiteral("appName"));
    layout->addWidget(name);

    m_spaceLabel = makeLabel(QStringLiteral("sem space"), true);
    m_spaceLabel->setToolTip(QStringLiteral("Space atual"));
    layout->addWidget(m_spaceLabel);

    m_branchLabel = makeLabel(QStringLiteral("—"), true);
    m_branchLabel->setToolTip(QStringLiteral("Branch do agente atual"));
    layout->addWidget(m_branchLabel);

    layout->addStretch(1);
    m_workingCounter = makeCounter(QStringLiteral("Agentes trabalhando"));
    m_blockedCounter = makeCounter(QStringLiteral("Agentes bloqueados"));
    m_doneCounter = makeCounter(QStringLiteral("Agentes concluídos"));
    connect(m_workingCounter, &QToolButton::clicked, this, [this] { selectFirstAgentWith(herdr::AgentStatus::Working); });
    connect(m_blockedCounter, &QToolButton::clicked, this, [this] { selectFirstAgentWith(herdr::AgentStatus::Blocked); });
    connect(m_doneCounter, &QToolButton::clicked, this, [this] { selectFirstAgentWith(herdr::AgentStatus::Done); });
    layout->addWidget(m_workingCounter);
    layout->addWidget(m_blockedCounter);
    layout->addWidget(m_doneCounter);

    auto* search = new QLineEdit;
    search->setObjectName(QStringLiteral("search"));
    search->setPlaceholderText(QStringLiteral("Buscar"));
    search->setFixedWidth(220);
    search->setFocusPolicy(Qt::ClickFocus);
    layout->addWidget(search);
    return bar;
}

QWidget* MainWindow::buildToolRail()
{
    auto* rail = new QWidget;
    rail->setObjectName(QStringLiteral("toolRail"));
    rail->setFixedWidth(72);
    auto* layout = new QVBoxLayout(rail);
    layout->setContentsMargins(6, 8, 6, 8);
    layout->setSpacing(6);

    auto* group = new QButtonGroup(rail);
    const QList<QPair<QString, Tool>> tools = {
        {QStringLiteral("Console"), Tool::Console},
        {QStringLiteral("Git"), Tool::Git},
        {QStringLiteral("Canal"), Tool::Channel},
    };
    for (const auto& [label, tool] : tools) {
        auto* button = new QToolButton;
        button->setObjectName(QStringLiteral("toolButton"));
        button->setText(label);
        button->setCheckable(true);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        group->addButton(button);
        connect(button, &QToolButton::clicked, this, [this, tool] { showTool(tool); });
        m_toolButtons.append(button);
        layout->addWidget(button);
    }
    layout->addStretch(1);
    return rail;
}

QWidget* MainWindow::buildPlaceholder(const QString& title, const QString& subtitle)
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addStretch(1);
    auto* heading = makeLabel(title);
    heading->setAlignment(Qt::AlignCenter);
    QFont font = heading->font();
    font.setPointSize(16);
    heading->setFont(font);
    layout->addWidget(heading);
    auto* sub = makeLabel(subtitle, true);
    sub->setAlignment(Qt::AlignCenter);
    layout->addWidget(sub);
    layout->addStretch(1);
    return page;
}

void MainWindow::buildStatusBar()
{
    m_connectionLabel = new QLabel(QStringLiteral("herdr · desconectado"));
    m_agentsLabel = new QLabel;
    m_worktreeLabel = new QLabel(QStringLiteral("nenhuma worktree"));
    statusBar()->addWidget(m_connectionLabel);
    statusBar()->addWidget(m_agentsLabel);
    statusBar()->addPermanentWidget(m_worktreeLabel);
}

}
