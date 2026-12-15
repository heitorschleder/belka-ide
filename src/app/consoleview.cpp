#include "consoleview.h"

#include "herdr/herdrtypes.h"
#include "terminal/terminalwidget.h"
#include "theme.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QVBoxLayout>

namespace belka::app {

namespace {

constexpr int kSidebarWidth = 260;
constexpr int kRowHeight = 44;
constexpr int kIdRole = Qt::UserRole;
constexpr int kSubtitleRole = Qt::UserRole + 1;
constexpr int kStatusRole = Qt::UserRole + 2;

QString hex(const QColor& color)
{
    return color.name(QColor::HexRgb);
}

QString consoleStyleSheet()
{
    return QStringLiteral(R"(
        QWidget#console { background: %1; }
        QWidget#sidebar { background: %1; }
        QListWidget { background: %1; border: none; outline: 0; }
        QLabel { color: %2; }
        QLabel#sectionLabel { color: %3; }
        QTabBar#consoleTabs::tab { background: %4; color: %2; padding: 6px 14px; border: none; }
        QTabBar#consoleTabs::tab:selected { background: %5; }
        QLabel#blockedBanner { background: %6; color: #1E2127; padding: 6px 12px; }
        QWidget#reviewBar { background: %7; border-top: 1px solid #1A1B1E; }
        QPushButton#reviewButton { background: %8; color: white; border: none; border-radius: 4px; padding: 4px 12px; }
    )")
        .arg(hex(theme::herdrBackground), hex(theme::text), hex(theme::textDim), hex(theme::tabInactive),
             hex(theme::tabActive), hex(theme::statusBlocked), hex(theme::panelBackground), hex(theme::accent));
}

QString statusName(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working:
        return QStringLiteral("trabalhando");
    case herdr::AgentStatus::Blocked:
        return QStringLiteral("bloqueado");
    case herdr::AgentStatus::Done:
        return QStringLiteral("concluído");
    case herdr::AgentStatus::Idle:
        return QStringLiteral("ocioso");
    case herdr::AgentStatus::Unknown:
        break;
    }
    return QStringLiteral("desconhecido");
}

QColor statusColor(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working:
        return theme::statusWorking;
    case herdr::AgentStatus::Blocked:
        return theme::statusBlocked;
    case herdr::AgentStatus::Done:
        return theme::statusDone;
    case herdr::AgentStatus::Idle:
    case herdr::AgentStatus::Unknown:
        break;
    }
    return theme::statusIdle;
}

QString changesText(int changes)
{
    if (changes == 1)
        return QStringLiteral("1 alteração");
    return QStringLiteral("%1 alterações").arg(changes);
}

QString filesText(int files)
{
    if (files == 1)
        return QStringLiteral("1 arquivo alterado");
    return QStringLiteral("%1 arquivos alterados").arg(files);
}

class RowDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return {kSidebarWidth, kRowHeight};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QRect rect = option.rect;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(rect, option.state.testFlag(QStyle::State_Selected) ? theme::sidebarSelection
                                                                              : theme::herdrBackground);

        const auto status = static_cast<herdr::AgentStatus>(index.data(kStatusRole).toInt());
        painter->setPen(Qt::NoPen);
        painter->setBrush(statusColor(status));
        painter->drawEllipse(QPointF(rect.left() + 16, rect.center().y()), 4.0, 4.0);

        const int left = rect.left() + 28;
        const int width = rect.width() - 36;

        painter->setPen(theme::text);
        painter->setFont(theme::uiFont(10));
        const QString title =
            painter->fontMetrics().elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, width);
        painter->drawText(QRect(left, rect.top() + 6, width, 18), Qt::AlignLeft | Qt::AlignVCenter, title);

        painter->setPen(theme::textDim);
        painter->setFont(theme::uiFont(9));
        const QString subtitle =
            painter->fontMetrics().elidedText(index.data(kSubtitleRole).toString(), Qt::ElideRight, width);
        painter->drawText(QRect(left, rect.top() + 24, width, 16), Qt::AlignLeft | Qt::AlignVCenter, subtitle);

        painter->restore();
    }
};

QListWidget* makeList()
{
    auto* list = new QListWidget;
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setTextElideMode(Qt::ElideRight);
    list->setItemDelegate(new RowDelegate(list));
    list->setFrameShape(QFrame::NoFrame);
    list->setUniformItemSizes(true);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    return list;
}

QLabel* sectionLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("sectionLabel"));
    label->setContentsMargins(11, 10, 11, 4);
    return label;
}

void addRow(QListWidget* list, const QString& title, const QString& subtitle, herdr::AgentStatus status,
            const QString& id)
{
    auto* item = new QListWidgetItem(title);
    item->setData(kIdRole, id);
    item->setData(kSubtitleRole, subtitle);
    item->setData(kStatusRole, static_cast<int>(status));
    list->addItem(item);
}

int rowOf(const QListWidget* list, const QString& id)
{
    for (int row = 0; row < list->count(); ++row) {
        if (list->item(row)->data(kIdRole).toString() == id)
            return row;
    }
    return -1;
}

QWidget* makeTerminal(const QString& program, const QStringList& arguments, const QString& cwd)
{
    auto* terminal = new terminal::TerminalWidget;
    terminal->start(program, arguments, cwd);
    return terminal;
}

QWidget* makePlaceholder(const QString& text)
{
    auto* label = new QLabel(text);
    label->setAlignment(Qt::AlignCenter);
    return label;
}

}

struct ConsoleView::Private {
    explicit Private(ConsoleView* owner) : q(owner) {}

    ConsoleView* q;
    bool attachEnabled = true;
    herdr::Snapshot snapshot;
    QHash<QString, int> changeCounts;
    QHash<QString, QString> branches;
    QString workspaceId;
    QString paneId;

    QListWidget* spaceList = nullptr;
    QListWidget* agentList = nullptr;
    QTabBar* tabs = nullptr;
    QLabel* blockedBanner = nullptr;
    QStackedWidget* views = nullptr;
    QWidget* reviewBar = nullptr;
    QLabel* reviewLabel = nullptr;
    QHash<QString, QWidget*> agentViews;
    QHash<QString, QWidget*> shellViews;

    const herdr::Workspace* workspace(const QString& id) const
    {
        for (const herdr::Workspace& ws : snapshot.workspaces) {
            if (ws.id == id)
                return &ws;
        }
        return nullptr;
    }

    bool hasWorkspace(const QString& id) const { return workspace(id) != nullptr; }

    const herdr::Agent* agent(const QString& pane) const
    {
        for (const herdr::Agent& a : snapshot.agents) {
            if (a.paneId == pane)
                return &a;
        }
        return nullptr;
    }

    bool paneIn(const QString& pane, const QString& ws) const
    {
        const herdr::Agent* a = agent(pane);
        return a && a->workspaceId == ws;
    }

    QList<herdr::Agent> panesOf(const QString& ws) const
    {
        QList<herdr::Agent> result;
        for (const herdr::Agent& a : snapshot.agents) {
            if (a.workspaceId == ws)
                result.append(a);
        }
        return result;
    }

    QString firstPaneOf(const QString& ws) const
    {
        for (const herdr::Agent& a : snapshot.agents) {
            if (a.workspaceId == ws)
                return a.paneId;
        }
        return {};
    }

    QString firstCwdOf(const QString& ws) const
    {
        for (const herdr::Agent& a : snapshot.agents) {
            if (a.workspaceId == ws)
                return a.cwd;
        }
        return {};
    }

    QString pickWorkspace() const
    {
        for (const herdr::Workspace& ws : snapshot.workspaces) {
            if (ws.focused)
                return ws.id;
        }
        return snapshot.workspaces.isEmpty() ? QString() : snapshot.workspaces.first().id;
    }

    QString spaceLabel(const QString& ws) const
    {
        const herdr::Workspace* found = workspace(ws);
        return found ? found->label : ws;
    }

    QString agentSubtitle(const herdr::Agent& a) const
    {
        const int changes = changeCounts.value(a.paneId);
        if (a.status != herdr::AgentStatus::Blocked && changes > 0)
            return a.agent + QStringLiteral(" · ") + changesText(changes);
        return a.agent + QStringLiteral(" · ") + statusName(a.status);
    }

    void moveTo(const QString& ws, const QString& pane)
    {
        const QString previousWorkspace = workspaceId;
        const QString previousPane = paneId;
        workspaceId = ws;
        paneId = pane;
        refresh();
        if (workspaceId != previousWorkspace)
            emit q->currentWorkspaceChanged(workspaceId);
        if (paneId != previousPane)
            emit q->currentAgentChanged(paneId);
    }

    void refresh()
    {
        rebuildSpaces();
        rebuildAgents();
        rebuildTabs();
        showCurrent();
    }

    void rebuildSpaces()
    {
        const QSignalBlocker blocker(spaceList);
        spaceList->clear();
        for (const herdr::Workspace& ws : snapshot.workspaces) {
            QString subtitle = QStringLiteral("#%1").arg(ws.number);
            const QString branch = branches.value(firstPaneOf(ws.id));
            if (!branch.isEmpty())
                subtitle += QStringLiteral(" · ") + branch;
            addRow(spaceList, ws.label, subtitle, ws.status, ws.id);
        }
        spaceList->setCurrentRow(rowOf(spaceList, workspaceId));
    }

    void rebuildAgents()
    {
        const QSignalBlocker blocker(agentList);
        agentList->clear();
        for (const herdr::Agent& a : snapshot.agents) {
            addRow(agentList, spaceLabel(a.workspaceId) + QStringLiteral(" · ") + a.title, agentSubtitle(a),
                   a.status, a.paneId);
        }
        agentList->setCurrentRow(rowOf(agentList, paneId));
    }

    void rebuildTabs()
    {
        const QSignalBlocker blocker(tabs);
        while (tabs->count() > 0)
            tabs->removeTab(0);

        int current = -1;
        for (const herdr::Agent& a : panesOf(workspaceId)) {
            const int index = tabs->addTab(a.title);
            tabs->setTabData(index, a.paneId);
            if (a.paneId == paneId)
                current = index;
        }
        const int term = tabs->addTab(QStringLiteral("Term"));
        tabs->setTabData(term, QString());
        tabs->setCurrentIndex(paneId.isEmpty() ? term : current);
    }

    void showCurrent()
    {
        QWidget* view = paneId.isEmpty() ? shellView(workspaceId) : agentView(paneId);
        if (view)
            views->setCurrentWidget(view);

        const herdr::Agent* current = agent(paneId);
        blockedBanner->setVisible(current && current->status == herdr::AgentStatus::Blocked);

        const int changes = changeCounts.value(paneId);
        const bool showReview = current && changes > 0;
        reviewBar->setVisible(showReview);
        if (showReview)
            reviewLabel->setText(filesText(changes) + QStringLiteral(" em ") + current->cwd);
    }

    QWidget* agentView(const QString& pane)
    {
        if (QWidget* existing = agentViews.value(pane, nullptr))
            return existing;
        if (!agent(pane))
            return nullptr;

        QWidget* view = attachEnabled
            ? makeTerminal(QStringLiteral("herdr"),
                           {QStringLiteral("agent"), QStringLiteral("attach"), pane}, QString())
            : makePlaceholder(QStringLiteral("attach desligado: ") + pane);
        agentViews.insert(pane, view);
        views->addWidget(view);
        return view;
    }

    QWidget* shellView(const QString& ws)
    {
        if (ws.isEmpty())
            return nullptr;
        if (QWidget* existing = shellViews.value(ws, nullptr))
            return existing;
        if (!hasWorkspace(ws))
            return nullptr;

        QWidget* view = attachEnabled
            ? makeTerminal(qEnvironmentVariable("SHELL", QStringLiteral("/bin/bash")), {}, firstCwdOf(ws))
            : makePlaceholder(QStringLiteral("shell desligado: ") + ws);
        shellViews.insert(ws, view);
        views->addWidget(view);
        return view;
    }

    void retire(QWidget* view)
    {
        views->removeWidget(view);
        if (auto* term = qobject_cast<terminal::TerminalWidget*>(view))
            term->terminate();
        view->deleteLater();
    }

    void dropVanishedViews()
    {
        for (auto it = agentViews.begin(); it != agentViews.end();) {
            if (agent(it.key())) {
                ++it;
            } else {
                retire(it.value());
                it = agentViews.erase(it);
            }
        }
        for (auto it = shellViews.begin(); it != shellViews.end();) {
            if (hasWorkspace(it.key())) {
                ++it;
            } else {
                retire(it.value());
                it = shellViews.erase(it);
            }
        }
    }
};

ConsoleView::ConsoleView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>(this))
{
    setObjectName(QStringLiteral("console"));
    setFont(theme::uiFont());
    setStyleSheet(consoleStyleSheet());

    auto* sidebar = new QWidget;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(kSidebarWidth);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);
    sideLayout->addWidget(sectionLabel(QStringLiteral("spaces")));
    d->spaceList = makeList();
    sideLayout->addWidget(d->spaceList, 1);
    sideLayout->addWidget(sectionLabel(QStringLiteral("agents")));
    d->agentList = makeList();
    sideLayout->addWidget(d->agentList, 2);

    auto* main = new QWidget;
    auto* mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    d->tabs = new QTabBar;
    d->tabs->setObjectName(QStringLiteral("consoleTabs"));
    d->tabs->setExpanding(false);
    d->tabs->setUsesScrollButtons(true);
    mainLayout->addWidget(d->tabs);

    d->blockedBanner = new QLabel(QStringLiteral("Agente aguardando permissão. Responda no próprio terminal."));
    d->blockedBanner->setObjectName(QStringLiteral("blockedBanner"));
    d->blockedBanner->setVisible(false);
    mainLayout->addWidget(d->blockedBanner);

    d->views = new QStackedWidget;
    mainLayout->addWidget(d->views, 1);

    d->reviewBar = new QWidget;
    d->reviewBar->setObjectName(QStringLiteral("reviewBar"));
    auto* reviewLayout = new QHBoxLayout(d->reviewBar);
    reviewLayout->setContentsMargins(12, 6, 12, 6);
    d->reviewLabel = new QLabel;
    auto* reviewButton = new QPushButton(QStringLiteral("Revisar alterações"));
    reviewButton->setObjectName(QStringLiteral("reviewButton"));
    reviewLayout->addWidget(d->reviewLabel);
    reviewLayout->addStretch();
    reviewLayout->addWidget(reviewButton);
    d->reviewBar->setVisible(false);
    mainLayout->addWidget(d->reviewBar);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(sidebar);
    root->addWidget(main, 1);

    connect(d->spaceList, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { selectWorkspace(item->data(kIdRole).toString()); });
    connect(d->agentList, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { selectAgent(item->data(kIdRole).toString()); });
    connect(d->tabs, &QTabBar::tabBarClicked, this,
            [this](int index) { selectAgent(d->tabs->tabData(index).toString()); });
    connect(reviewButton, &QPushButton::clicked, this, [this] { emit reviewRequested(d->paneId); });
}

ConsoleView::~ConsoleView() = default;

void ConsoleView::setAttachEnabled(bool enabled)
{
    d->attachEnabled = enabled;
}

void ConsoleView::setSnapshot(const herdr::Snapshot& snapshot)
{
    d->snapshot = snapshot;
    d->dropVanishedViews();

    const QString ws = d->hasWorkspace(d->workspaceId) ? d->workspaceId : d->pickWorkspace();
    const bool keepPane = d->paneId.isEmpty() ? ws == d->workspaceId : d->paneIn(d->paneId, ws);
    d->moveTo(ws, keepPane ? d->paneId : d->firstPaneOf(ws));
}

void ConsoleView::setAgentStatus(const QString& paneId, herdr::AgentStatus status)
{
    for (herdr::Agent& a : d->snapshot.agents) {
        if (a.paneId == paneId)
            a.status = status;
    }
    d->refresh();
}

void ConsoleView::setChangeCounts(const QHash<QString, int>& changedFilesByPane)
{
    d->changeCounts = changedFilesByPane;
    d->refresh();
}

void ConsoleView::setBranches(const QHash<QString, QString>& branchByPane)
{
    d->branches = branchByPane;
    d->refresh();
}

QString ConsoleView::currentWorkspaceId() const
{
    return d->workspaceId;
}

QString ConsoleView::currentPaneId() const
{
    return d->paneId;
}

void ConsoleView::selectWorkspace(const QString& workspaceId)
{
    if (!d->hasWorkspace(workspaceId))
        return;
    d->moveTo(workspaceId, d->firstPaneOf(workspaceId));
}

void ConsoleView::selectAgent(const QString& paneId)
{
    if (paneId.isEmpty()) {
        d->moveTo(d->workspaceId, QString());
        return;
    }
    if (const herdr::Agent* a = d->agent(paneId))
        d->moveTo(a->workspaceId, paneId);
}

}
