#include "mainwindow.h"

#include "consoleview.h"
#include "frameless.h"
#include "icons.h"
#include "settingsdialog.h"
#include "toolrail.h"
#include "topbar.h"
#include "gittoolview.h"
#include "newagentdialog.h"
#include "theme.h"

#include "herdr/herdrclient.h"
#include "review/commentpopover.h"
#include "review/reviewsender.h"
#include "review/reviewsession.h"
#include "review/sendreviewdialog.h"

#include <QApplication>
#include <QCursor>
#include <QDialog>
#include <QDir>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QEvent>
#include <QMenu>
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
constexpr int kStatusMessageMs = 8000;
constexpr int kBulletSize = 10;

QString dialogStyleSheet()
{
    return QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; }");
}

bool askName(QWidget* parent, const QString& title, const QString& current, QString& name)
{
    QInputDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setLabelText(QStringLiteral("Nome"));
    dialog.setTextValue(current);
    dialog.setStyleSheet(dialogStyleSheet());
    if (dialog.exec() != QDialog::Accepted)
        return false;
    name = dialog.textValue().trimmed();
    return true;
}

QString firstLine(const QByteArray& text)
{
    const QStringList lines = QString::fromUtf8(text).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    return lines.isEmpty() ? QString() : lines.first().trimmed();
}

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

    m_herdr = new herdr::HerdrClient(this);
    m_scanner = new git::WorktreeScanner(this);
    m_review = new review::ReviewSession(this);
    m_sender = new review::ReviewSender(this);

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
    m_git = new GitToolView;
    m_tools = new QStackedWidget;
    m_tools->addWidget(m_console);
    m_tools->addWidget(m_git);
    m_tools->addWidget(buildPlaceholder(QStringLiteral("Canal"), QStringLiteral("Mensagens entre os agentes")));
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
    m_herdr->start();
}

MainWindow::~MainWindow() = default;

void MainWindow::showTool(Tool tool)
{
    const int index = static_cast<int>(tool);
    m_tools->setCurrentIndex(index);
    m_rail->setCurrent(static_cast<ToolRail::Tool>(index));
}

void MainWindow::connectHerdr()
{
    const auto applyHerdrState = [this](bool connected) {
        if (connected) {
            m_console->setHerdrState(ConsoleView::HerdrState::Connected);
            return;
        }
        const bool installed = !QStandardPaths::findExecutable(QStringLiteral("herdr")).isEmpty();
        m_console->setHerdrState(installed ? ConsoleView::HerdrState::NotRunning
                                           : ConsoleView::HerdrState::NotInstalled);
    };
    connect(m_herdr, &herdr::HerdrClient::connectedChanged, this, [this, applyHerdrState](bool connected) {
        m_connectionLabel->setText(connected ? QStringLiteral("herdr · socket conectado")
                                             : QStringLiteral("herdr · desconectado"));
        applyHerdrState(connected);
    });
    applyHerdrState(false);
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
    if (!m_pendingAgentPane.isEmpty() && m_herdr->snapshot().findAgent(m_pendingAgentPane)) {
        m_console->selectAgent(m_pendingAgentPane);
        m_pendingAgentPane.clear();
    }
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
    QHash<QString, int> filesByWorktree;
    for (const herdr::Agent& agent : m_herdr->snapshot().agents) {
        if (agent.workspaceId != workspaceId)
            continue;
        const auto it = m_worktrees.constFind(agent.paneId);
        if (it == m_worktrees.constEnd() || !it->error.isEmpty() || it->changedFiles == 0)
            continue;
        targets.append({agent.paneId, agent.title, it->worktree, it->baseRef});
        filesByWorktree.insert(it->worktree, it->changedFiles);
    }
    m_git->setTargets(targets);
    int changedFiles = 0;
    for (const int count : std::as_const(filesByWorktree))
        changedFiles += count;
    m_rail->setBadge(ToolRail::Tool::Git, changedFiles, theme::accent);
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
    const herdr::Snapshot& snapshot = m_herdr->snapshot();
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

QStringList renameSpaceArgs(const QString& workspaceId, const QString& name)
{
    return {QStringLiteral("workspace"), QStringLiteral("rename"), workspaceId, name};
}

QStringList renameAgentArgs(const QString& paneId, const QString& name)
{
    return {QStringLiteral("agent"), QStringLiteral("rename"), paneId, name};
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
    connect(m_rail, &ToolRail::settingsRequested, this, [this] { SettingsDialog(this).exec(); });
    connect(m_git, &GitToolView::backToConsoleRequested, this, [this](const QString& paneId) {
        showTool(Tool::Console);
        if (!paneId.isEmpty())
            m_console->selectAgent(paneId);
    });
    connect(m_console, &ConsoleView::newSpaceRequested, this, &MainWindow::createSpace);
    connect(m_console, &ConsoleView::newAgentRequested, this, &MainWindow::createAgent);
    connect(m_console, &ConsoleView::renameSpaceRequested, this, &MainWindow::renameSpace);
    connect(m_console, &ConsoleView::renameAgentRequested, this, &MainWindow::renameAgent);
}

void MainWindow::renameSpace(const QString& workspaceId)
{
    QString current;
    for (const herdr::Workspace& workspace : m_herdr->snapshot().workspaces) {
        if (workspace.id == workspaceId) {
            current = workspace.label;
            break;
        }
    }
    QString name;
    if (!askName(this, QStringLiteral("Renomear space"), current, name) || name.isEmpty() || name == current)
        return;
    runHerdrRename(renameSpaceArgs(workspaceId, name), QStringLiteral("Space renomeado"));
}

void MainWindow::renameAgent(const QString& paneId)
{
    const herdr::Agent* agent = m_herdr->snapshot().findAgent(paneId);
    const QString current = agent ? agent->title : QString();
    QString name;
    if (!askName(this, QStringLiteral("Renomear agente"), current, name) || name.isEmpty() || name == current)
        return;
    runHerdrRename(renameAgentArgs(paneId, name), QStringLiteral("Agente renomeado"));
}

void MainWindow::runHerdrRename(const QStringList& args, const QString& doneMessage)
{
    auto* process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, doneMessage](int exitCode) {
        const QString message = exitCode == 0 ? doneMessage
                                              : QStringLiteral("Falha ao renomear: %1").arg(firstLine(process->readAllStandardError()));
        statusBar()->showMessage(message, kStatusMessageMs);
        process->deleteLater();
    });
    process->start(QStringLiteral("herdr"), args);
}

void MainWindow::createSpace()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Novo space"));
    dialog.setStyleSheet(dialogStyleSheet());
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
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted || label->text().trimmed().isEmpty())
        return;

    auto* process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process](int exitCode) {
        const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed();
        statusBar()->showMessage(exitCode == 0 ? QStringLiteral("Space criado")
                                               : QStringLiteral("Falha ao criar o space: %1").arg(error),
                                 kStatusMessageMs);
        process->deleteLater();
    });
    process->start(QStringLiteral("herdr"), {QStringLiteral("workspace"), QStringLiteral("create"), QStringLiteral("--label"),
                                             label->text().trimmed(), QStringLiteral("--cwd"), folder->text(),
                                             QStringLiteral("--no-focus")});
}

void MainWindow::createAgent(const QString& workspaceId)
{
    const herdr::Snapshot snapshot = m_herdr->snapshot();
    NewAgentDialog dialog(newagent::defaultFolder(snapshot, workspaceId), this);
    if (dialog.exec() != QDialog::Accepted || dialog.agentName().isEmpty() || dialog.folder().isEmpty())
        return;

    const QString name = dialog.agentName();
    const QString kind = dialog.agentKind();
    statusBar()->showMessage(QStringLiteral("Criando agente %1…").arg(name));
    runHerdr(newagent::tabCreateArgs(workspaceId, dialog.folder(), name),
             [this, name, kind](bool ok, const QByteArray& out, const QString& error) {
                 const QString paneId = ok ? newagent::paneIdFromTabCreate(out) : QString();
                 if (paneId.isEmpty()) {
                     statusBar()->showMessage(QStringLiteral("Falha ao criar agente: %1")
                                                  .arg(ok ? QStringLiteral("saída inesperada do herdr") : error),
                                              kStatusMessageMs);
                     return;
                 }
                 runHerdr(newagent::agentStartArgs(name, kind, paneId),
                          [this, name, paneId](bool started, const QByteArray&, const QString& startError) {
                              if (started) {
                                  m_pendingAgentPane = paneId;
                                  statusBar()->showMessage(QStringLiteral("Agente %1 criado").arg(name), kStatusMessageMs);
                              } else {
                                  statusBar()->showMessage(QStringLiteral("Aba criada, mas falha ao iniciar o agente %1: %2")
                                                               .arg(name, startError),
                                                           kStatusMessageMs);
                              }
                          });
             });
}

void MainWindow::runHerdr(const QStringList& args,
                          const std::function<void(bool, const QByteArray&, const QString&)>& done)
{
    auto* process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        done(false, {}, process->errorString());
        process->deleteLater();
    });
    connect(process, &QProcess::finished, this, [process, done](int exitCode, QProcess::ExitStatus status) {
        const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed().section(QLatin1Char('\n'), 0, 0);
        done(status == QProcess::NormalExit && exitCode == 0, process->readAllStandardOutput(), error);
        process->deleteLater();
    });
    process->start(QStringLiteral("herdr"), args);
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
    for (const herdr::Workspace& workspace : m_herdr->snapshot().workspaces) {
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
    dialog.setStyleSheet(QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; } QLabel[dim=\"true\"] { color: #9DA0A8; }"));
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
    dialog.exec();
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
