#include "consoleview.h"

#include "herdr/herdrtypes.h"
#include "icons.h"
#include "island.h"
#include "terminal/terminalwidget.h"
#include "theme.h"

#include <QAbstractItemView>
#include <QDesktopServices>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QTransform>
#include <QUrl>
#include <QVBoxLayout>

#include <functional>

namespace belka::app {

namespace {

constexpr int kSidebarWidth = 290;
constexpr int kMinSidebarWidth = 200;
constexpr int kMaxSidebarWidth = 520;
constexpr int kMainMinWidth = 400;
constexpr int kCollapsedWidth = 28;
constexpr int kSidebarHeaderHeight = 30;
constexpr int kRowHeight = 36;
constexpr int kRowMargin = 6;
constexpr int kRowRadius = 4;
constexpr int kTabDotSize = 12;
constexpr int kSectionHeaderHeight = 30;
constexpr int kChevronSize = 12;
constexpr int kTabStripHeight = 32;
constexpr int kIdRole = Qt::UserRole;
constexpr int kLeadRole = Qt::UserRole + 1;
constexpr int kRestRole = Qt::UserRole + 2;
constexpr int kSubtitleRole = Qt::UserRole + 3;
constexpr int kStatusRole = Qt::UserRole + 4;
constexpr int kAlertRole = Qt::UserRole + 5;

const QColor kIconNeutral(0x9D, 0xA0, 0xA8);
const QString kSidebarCollapsedKey = QStringLiteral("console/sidebarCollapsed");
const QString kSpacesCollapsedKey = QStringLiteral("console/spacesCollapsed");
const QString kAgentsCollapsedKey = QStringLiteral("console/agentsCollapsed");
const QString kSidebarWidthKey = QStringLiteral("console/sidebarWidth");

QString hex(const QColor& color)
{
    return color.name(QColor::HexRgb);
}

QString consoleStyleSheet()
{
    return QStringLiteral(R"(
        QWidget#console { background: %1; }
        QWidget#sidebar, QWidget#collapsedStrip, QWidget#terminalFrame { background: %2; }
        QWidget#sidebarFooter { border-bottom: 1px solid %4; }
        QSplitter#sidebarSplit::handle { background: %4; }
        QListWidget { background: %2; border: none; outline: 0; }
        QLabel { color: #C8CCD4; }
        QLabel#islandTitle { color: #DFE1E5; font-size: %9px; font-weight: bold; }
        QLabel#sectionLabel { color: #C8CCD4; font-size: %10px; }
        QLabel#sidebarAction { color: #7F8691; }
        QWidget#headerSeparator { background: %4; }
        QToolButton#sidebarToggle { background: transparent; border: none; border-radius: 4px; }
        QToolButton#sidebarToggle:hover { background: %6; }
        QToolButton#newSpaceButton { background: transparent; color: #9DA0A8; border: none; border-radius: 4px; padding: 2px 6px; }
        QToolButton#newSpaceButton:hover { background: %6; color: #DFE1E5; }
        QWidget#tabStrip { background: %2; border-bottom: 1px solid %4; }
        QTabBar#consoleTabs { background: transparent; border: none; }
        QTabBar#consoleTabs::tab { background: transparent; color: #9DA0A8; padding: 0 12px; margin: 4px 2px;
                                   height: 23px; border: none; border-radius: 4px; }
        QTabBar#consoleTabs::tab:hover:!selected { background: %6; }
        QTabBar#consoleTabs::tab:selected { background: %5; color: #DFE1E5; }
        QLabel#blockedBanner { background: %7; color: #1E2127; padding: 6px 12px; }
        QWidget#reviewBar { background: %3; border-top: 1px solid %4; }
        QLabel#reviewLabel { color: #9DA0A8; }
        QPushButton#reviewButton { background: %8; color: #FFFFFF; border: none; border-radius: 4px; padding: 4px 12px; }
        QLabel#emptyTitle { color: #DFE1E5; font-size: %11px; font-weight: bold; }
        QLabel#emptyText { color: #9DA0A8; font-size: %12px; }
        QPushButton#herdrLinkButton { background: transparent; color: #C8CCD4; border: 1px solid #4A5466;
                                      border-radius: 4px; padding: 4px 12px; }
        QPushButton#herdrLinkButton:hover { background: %6; }
    )")
        .arg(hex(theme::chrome), hex(theme::island), hex(theme::islandToolbar), hex(theme::separator),
             hex(theme::selection), hex(theme::hover), hex(theme::statusBlocked), hex(theme::accent))
        .arg(theme::px(13))
        .arg(theme::px(12))
        .arg(theme::px(16))
        .arg(theme::px(13));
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

QString statusGlyph(herdr::AgentStatus status)
{
    switch (status) {
    case herdr::AgentStatus::Working:
    case herdr::AgentStatus::Blocked:
        return QStringLiteral("●");
    case herdr::AgentStatus::Done:
    case herdr::AgentStatus::Idle:
        return QStringLiteral("○");
    case herdr::AgentStatus::Unknown:
        break;
    }
    return QStringLiteral("·");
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

QIcon statusDot(herdr::AgentStatus status)
{
    QPixmap pixmap(kTabDotSize, kTabDotSize);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setFont(theme::monoFont(9));
    painter.setPen(statusColor(status));
    painter.drawText(pixmap.rect(), Qt::AlignCenter, statusGlyph(status));
    return QIcon(pixmap);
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

QString elided(const QFontMetrics& metrics, const QString& text, int width)
{
    return metrics.elidedText(text, Qt::ElideRight, qMax(0, width));
}

QSettings sidebarSettings()
{
    return QSettings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
}

class RowDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return {kSidebarWidth, theme::px(kRowHeight)};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QRect rect = option.rect;
        const QRect row = rect.adjusted(kRowMargin, 0, -kRowMargin, 0);
        const auto status = static_cast<herdr::AgentStatus>(index.data(kStatusRole).toInt());
        const int textLeft = row.left() + 18;
        const int textWidth = row.right() - textLeft - 4;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(rect, theme::island);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? theme::selection : theme::hover);
            painter->drawRoundedRect(row, kRowRadius, kRowRadius);
        }

        painter->setFont(theme::monoFont(10));
        painter->setPen(statusColor(status));
        painter->drawText(QRect(row.left(), rect.top() + 2, 16, 17), Qt::AlignCenter, statusGlyph(status));

        QFont bold = theme::monoFont(10);
        bold.setBold(true);
        const QFontMetrics boldMetrics(bold);
        const QString lead = elided(boldMetrics, index.data(kLeadRole).toString(), textWidth);
        const int leadWidth = boldMetrics.horizontalAdvance(lead);
        painter->setFont(bold);
        painter->setPen(theme::text);
        painter->drawText(QRect(textLeft, rect.top() + 2, leadWidth, 17), Qt::AlignLeft | Qt::AlignVCenter, lead);

        const QFont regular = theme::monoFont(10);
        const QFontMetrics regularMetrics(regular);
        const QString rest = elided(regularMetrics, index.data(kRestRole).toString(), textWidth - leadWidth);
        painter->setFont(regular);
        painter->setPen(theme::textDim);
        painter->drawText(QRect(textLeft + leadWidth, rect.top() + 2, textWidth - leadWidth, 17),
                          Qt::AlignLeft | Qt::AlignVCenter, rest);

        const QString subtitle = elided(regularMetrics, index.data(kSubtitleRole).toString(), textWidth);
        painter->setPen(index.data(kAlertRole).toBool() ? theme::statusBlocked : theme::textDim);
        painter->drawText(QRect(textLeft, rect.top() + 18, textWidth, 16), Qt::AlignLeft | Qt::AlignVCenter,
                          subtitle);
        painter->restore();
    }
};

struct RowData {
    QString id;
    QString lead;
    QString rest;
    QString subtitle;
    herdr::AgentStatus status;
    bool alert;
};

QListWidget* makeList(const QString& name)
{
    auto* list = new QListWidget;
    list->setObjectName(name);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setTextElideMode(Qt::ElideRight);
    list->setItemDelegate(new RowDelegate(list));
    list->setFrameShape(QFrame::NoFrame);
    list->setUniformItemSizes(true);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    return list;
}

QWidget* styledWidget(const QString& name)
{
    auto* widget = new QWidget;
    widget->setObjectName(name);
    widget->setAttribute(Qt::WA_StyledBackground);
    return widget;
}

QLabel* sectionLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("sectionLabel"));
    return label;
}

QLabel* actionLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("sidebarAction"));
    label->setFont(theme::monoFont(10));
    return label;
}

QToolButton* toggleButton(icons::Icon which, const QString& tooltip)
{
    auto* button = new QToolButton;
    button->setObjectName(QStringLiteral("sidebarToggle"));
    button->setIcon(icons::icon(which, kIconNeutral, 16));
    button->setIconSize(QSize(16, 16));
    button->setFixedSize(24, 24);
    button->setToolTip(tooltip);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QToolButton* newSpaceButton()
{
    auto* button = new QToolButton;
    button->setObjectName(QStringLiteral("newSpaceButton"));
    button->setText(QStringLiteral("+ Novo space"));
    button->setFont(theme::monoFont(10));
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QWidget* spaceActionBar(QToolButton* newSpace)
{
    auto* bar = styledWidget(QStringLiteral("sidebarFooter"));
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->addWidget(newSpace);
    layout->addStretch();
    return bar;
}

QPixmap chevronPixmap(bool collapsed)
{
    QPixmap pixmap = icons::icon(icons::Icon::ChevronDown, kIconNeutral, kChevronSize)
                         .pixmap(kChevronSize, kChevronSize);
    if (collapsed)
        pixmap = pixmap.transformed(QTransform().rotate(-90), Qt::SmoothTransformation);
    return pixmap;
}

class SectionHeader : public QWidget {
public:
    SectionHeader(const QString& title, const QString& objectName)
    {
        setObjectName(objectName);
        setFixedHeight(kSectionHeaderHeight);
        setCursor(Qt::PointingHandCursor);

        m_chevron = new QLabel;
        m_chevron->setFixedSize(kChevronSize, kChevronSize);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(12, 0, 6, 0);
        layout->setSpacing(6);
        layout->addWidget(m_chevron);
        layout->addWidget(sectionLabel(title));
        layout->addStretch();
        setCollapsed(false);
    }

    void setCollapsed(bool collapsed)
    {
        m_chevron->setPixmap(chevronPixmap(collapsed));
    }

    void addTrailing(QWidget* widget)
    {
        static_cast<QHBoxLayout*>(layout())->addWidget(widget);
    }

    void setOnClick(std::function<void()> onClick)
    {
        m_onClick = std::move(onClick);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && m_onClick) {
            m_onClick();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

private:
    QLabel* m_chevron = nullptr;
    std::function<void()> m_onClick;
};

class SplitResizeWatcher : public QObject {
public:
    SplitResizeWatcher(QWidget* target, std::function<void()> onResize)
        : QObject(target), m_onResize(std::move(onResize))
    {
        target->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Resize && watched == parent())
            m_onResize();
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void()> m_onResize;
};

void addRow(QListWidget* list, const RowData& data)
{
    auto* item = new QListWidgetItem(data.lead + data.rest);
    item->setData(kIdRole, data.id);
    item->setData(kLeadRole, data.lead);
    item->setData(kRestRole, data.rest);
    item->setData(kSubtitleRole, data.subtitle);
    item->setData(kStatusRole, static_cast<int>(data.status));
    item->setData(kAlertRole, data.alert);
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

QWidget* framed(QWidget* content)
{
    auto* frame = styledWidget(QStringLiteral("terminalFrame"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(6, 4, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(content);
    return frame;
}

QWidget* makeTerminal(const QString& program, const QStringList& arguments, const QString& cwd)
{
    auto* terminal = new terminal::TerminalWidget;
    terminal->setFont(theme::monoFont(10));
    terminal->start(program, arguments, cwd);
    return framed(terminal);
}

QWidget* makePlaceholder(const QString& text)
{
    auto* label = new QLabel(text);
    label->setAlignment(Qt::AlignCenter);
    return framed(label);
}

class SplitterHandle : public QSplitterHandle {
public:
    SplitterHandle(Qt::Orientation orientation, QSplitter* parent) : QSplitterHandle(orientation, parent)
    {
        setCursor(Qt::SplitHCursor);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (!m_hovered)
            return;
        QPainter painter(this);
        painter.fillRect(QRect((width() - 2) / 2, 0, 2, height()), theme::accent);
    }

    void enterEvent(QEnterEvent*) override
    {
        m_hovered = true;
        update();
    }

    void leaveEvent(QEvent*) override
    {
        m_hovered = false;
        update();
    }

private:
    bool m_hovered = false;
};

class ColumnSplitter : public QSplitter {
public:
    using QSplitter::QSplitter;

    void setAfterResize(std::function<void()> afterResize)
    {
        m_afterResize = std::move(afterResize);
    }

protected:
    QSplitterHandle* createHandle() override
    {
        return new SplitterHandle(orientation(), this);
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QSplitter::resizeEvent(event);
        if (m_afterResize)
            m_afterResize();
    }

private:
    std::function<void()> m_afterResize;
};

}

struct ConsoleView::Private {
    explicit Private(ConsoleView* owner) : q(owner) {}

    ConsoleView* q;
    bool attachEnabled = true;
    bool sidebarCollapsed = false;
    bool spacesCollapsed = false;
    bool agentsCollapsed = false;
    bool sectionsPending = true;
    bool columnsPending = true;
    int sidebarWidth = kSidebarWidth;
    herdr::Snapshot snapshot;
    QHash<QString, int> changeCounts;
    QHash<QString, QString> branches;
    QString workspaceId;
    QString paneId;

    QWidget* sidebar = nullptr;
    QWidget* collapsedStrip = nullptr;
    QWidget* leftPane = nullptr;
    QWidget* leftIsland = nullptr;
    ColumnSplitter* columns = nullptr;
    QSplitter* split = nullptr;
    SectionHeader* spacesHeader = nullptr;
    SectionHeader* agentsHeader = nullptr;
    QWidget* spaceActionBar = nullptr;
    QToolButton* newSpace = nullptr;
    QListWidget* spaceList = nullptr;
    QListWidget* agentList = nullptr;
    QTabBar* tabs = nullptr;
    QLabel* blockedBanner = nullptr;
    QStackedWidget* views = nullptr;
    QWidget* reviewBar = nullptr;
    QLabel* reviewLabel = nullptr;
    QPushButton* reviewButton = nullptr;
    QWidget* tabStrip = nullptr;
    QWidget* emptyState = nullptr;
    QLabel* emptyTitle = nullptr;
    QLabel* emptyText = nullptr;
    QPushButton* herdrLink = nullptr;
    ConsoleView::HerdrState herdrState = ConsoleView::HerdrState::Connected;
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

    void applyFonts()
    {
        q->setFont(theme::uiFont());
        q->setStyleSheet(consoleStyleSheet());
        for (QLabel* label : q->findChildren<QLabel*>(QStringLiteral("sidebarAction")))
            label->setFont(theme::monoFont(10));
        tabs->setFont(theme::monoFont(10));
        reviewLabel->setFont(theme::monoFont(10));
        reviewButton->setFont(theme::monoFont(10));
        newSpace->setFont(theme::monoFont(10));
        for (terminal::TerminalWidget* term : q->findChildren<terminal::TerminalWidget*>())
            term->setFont(theme::monoFont(10));
        refresh();
        spaceList->viewport()->update();
        agentList->viewport()->update();
    }

    void applySidebarState()
    {
        sidebar->setVisible(!sidebarCollapsed);
        collapsedStrip->setVisible(sidebarCollapsed);
        applyColumns();
    }

    void applyColumns()
    {
        const int leftMax = sidebarCollapsed ? kCollapsedWidth : kMaxSidebarWidth;
        const int leftMin = sidebarCollapsed ? kCollapsedWidth : kMinSidebarWidth;
        leftIsland->setMinimumWidth(leftMin);
        leftIsland->setMaximumWidth(leftMax);
        columns->handle(1)->setAttribute(Qt::WA_TransparentForMouseEvents, sidebarCollapsed);
        placeColumns();
    }

    void placeColumns()
    {
        const int total = columns->width() - columns->handleWidth();
        columnsPending = total < kMinSidebarWidth + kMainMinWidth;
        if (columnsPending)
            return;
        const int leftSize = sidebarCollapsed ? kCollapsedWidth : sidebarWidth;
        columns->setSizes({leftSize, total - leftSize});
    }

    void applySections()
    {
        spacesHeader->setCollapsed(spacesCollapsed);
        agentsHeader->setCollapsed(agentsCollapsed);
        spaceList->setVisible(!spacesCollapsed);
        spaceActionBar->setVisible(!spacesCollapsed);
        agentList->setVisible(!agentsCollapsed);
        layoutSections();
    }

    void toggleSection(bool spaces)
    {
        bool& collapsed = spaces ? spacesCollapsed : agentsCollapsed;
        collapsed = !collapsed;
        applySections();
        QSettings settings = sidebarSettings();
        settings.setValue(spaces ? kSpacesCollapsedKey : kAgentsCollapsedKey, collapsed);
    }

    void layoutSections()
    {
        const int total = split->height() - split->handleWidth();
        if (total <= 0) {
            sectionsPending = true;
            return;
        }
        sectionsPending = false;
        const int spacesSize = spacesCollapsed     ? kSectionHeaderHeight
                               : agentsCollapsed ? total - kSectionHeaderHeight
                                                 : total * 10 / 23;
        split->setSizes({spacesSize, total - spacesSize});
    }

    void rebuildSpaces()
    {
        const QSignalBlocker blocker(spaceList);
        spaceList->clear();
        for (const herdr::Workspace& ws : snapshot.workspaces) {
            const QString branch = branches.value(firstPaneOf(ws.id));
            addRow(spaceList, RowData{ws.id, ws.label, {}, branch, ws.status, false});
        }
        spaceList->setCurrentRow(rowOf(spaceList, workspaceId));
    }

    void rebuildAgents()
    {
        const QSignalBlocker blocker(agentList);
        agentList->clear();
        for (const herdr::Agent& a : snapshot.agents) {
            addRow(agentList,
                   RowData{a.paneId, spaceLabel(a.workspaceId), QStringLiteral(" · ") + a.title, agentSubtitle(a),
                           a.status, a.status == herdr::AgentStatus::Blocked});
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
            const int index = tabs->addTab(statusDot(a.status), a.title);
            tabs->setTabData(index, a.paneId);
            if (a.paneId == paneId)
                current = index;
        }
        const int term = tabs->addTab(QStringLiteral("Term"));
        tabs->setTabData(term, QString());
        const int plus = tabs->addTab(QStringLiteral("+"));
        tabs->setTabData(plus, QStringLiteral("+"));
        tabs->setTabToolTip(plus, QStringLiteral("Novo agente"));
        tabs->setCurrentIndex(paneId.isEmpty() ? term : current);
    }

    void showCurrent()
    {
        QWidget* view = paneId.isEmpty() ? shellView(workspaceId) : agentView(paneId);
        if (view)
            views->setCurrentWidget(view);

        const bool live = herdrState == ConsoleView::HerdrState::Connected;
        const herdr::Agent* current = agent(paneId);
        blockedBanner->setVisible(live && current && current->status == herdr::AgentStatus::Blocked);

        const int changes = changeCounts.value(paneId);
        const bool showReview = live && current && changes > 0;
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
        if (auto* term = view->findChild<terminal::TerminalWidget*>())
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

    d->sidebar = styledWidget(QStringLiteral("sidebar"));
    auto* sideLayout = new QVBoxLayout(d->sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    auto* islandHeader = styledWidget(QStringLiteral("consoleHeader"));
    auto* headerLayout = new QHBoxLayout(islandHeader);
    headerLayout->setContentsMargins(12, 8, 6, 8);
    auto* islandTitle = new QLabel(QStringLiteral("Console"));
    islandTitle->setObjectName(QStringLiteral("islandTitle"));
    headerLayout->addWidget(islandTitle);
    headerLayout->addStretch();
    sideLayout->addWidget(islandHeader);

    auto* separatorHolder = new QWidget;
    auto* separatorLayout = new QHBoxLayout(separatorHolder);
    separatorLayout->setContentsMargins(6, 0, 6, 0);
    separatorLayout->setSpacing(0);
    auto* separator = styledWidget(QStringLiteral("headerSeparator"));
    separator->setFixedHeight(1);
    separatorLayout->addWidget(separator);
    sideLayout->addWidget(separatorHolder);

    d->split = new QSplitter(Qt::Vertical);
    QSplitter* split = d->split;
    split->setObjectName(QStringLiteral("sidebarSplit"));
    split->setHandleWidth(1);
    split->setChildrenCollapsible(false);

    auto* spacesPane = new QWidget;
    auto* spacesLayout = new QVBoxLayout(spacesPane);
    spacesLayout->setContentsMargins(0, 0, 0, 0);
    spacesLayout->setSpacing(0);
    d->spacesHeader = new SectionHeader(QStringLiteral("spaces"), QStringLiteral("spacesSection"));
    spacesLayout->addWidget(d->spacesHeader);
    d->spaceList = makeList(QStringLiteral("spaceList"));
    spacesLayout->addWidget(d->spaceList, 1);
    d->newSpace = newSpaceButton();
    d->spaceActionBar = spaceActionBar(d->newSpace);
    spacesLayout->addWidget(d->spaceActionBar);
    split->addWidget(spacesPane);

    auto* agentsPane = new QWidget;
    auto* agentsLayout = new QVBoxLayout(agentsPane);
    agentsLayout->setContentsMargins(0, 0, 0, 0);
    agentsLayout->setSpacing(0);
    d->agentsHeader = new SectionHeader(QStringLiteral("agents"), QStringLiteral("agentsSection"));
    d->agentsHeader->addTrailing(actionLabel(QStringLiteral("agrupado")));
    agentsLayout->addWidget(d->agentsHeader);
    d->agentList = makeList(QStringLiteral("agentList"));
    agentsLayout->addWidget(d->agentList, 1);
    split->addWidget(agentsPane);

    split->setStretchFactor(0, 10);
    split->setStretchFactor(1, 13);
    sideLayout->addWidget(split, 1);

    d->collapsedStrip = styledWidget(QStringLiteral("collapsedStrip"));
    d->collapsedStrip->setFixedWidth(kCollapsedWidth);
    auto* stripLayout = new QVBoxLayout(d->collapsedStrip);
    stripLayout->setContentsMargins(2, 3, 1, 0);
    stripLayout->setSpacing(0);
    auto* expandButton = toggleButton(icons::Icon::SidebarExpand, QStringLiteral("Mostrar lista (Ctrl+Shift+B)"));
    stripLayout->addWidget(expandButton);
    stripLayout->addStretch();

    auto* main = new QWidget;
    auto* mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    d->tabs = new QTabBar;
    d->tabs->setObjectName(QStringLiteral("consoleTabs"));
    d->tabs->setFont(theme::monoFont(10));
    d->tabs->setExpanding(false);
    d->tabs->setUsesScrollButtons(true);
    d->tabs->setDrawBase(false);
    d->tabs->setFixedHeight(kTabStripHeight - 1);
    d->tabStrip = styledWidget(QStringLiteral("tabStrip"));
    d->tabStrip->setFixedHeight(kTabStripHeight);
    auto* tabStripLayout = new QHBoxLayout(d->tabStrip);
    tabStripLayout->setContentsMargins(0, 0, 0, 0);
    tabStripLayout->setSpacing(0);
    tabStripLayout->addWidget(d->tabs);
    mainLayout->addWidget(d->tabStrip);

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
    d->reviewLabel->setObjectName(QStringLiteral("reviewLabel"));
    d->reviewLabel->setFont(theme::monoFont(10));
    d->reviewButton = new QPushButton(QStringLiteral("Revisar alterações"));
    d->reviewButton->setObjectName(QStringLiteral("reviewButton"));
    d->reviewButton->setFont(theme::monoFont(10));
    reviewLayout->addWidget(d->reviewLabel);
    reviewLayout->addStretch();
    reviewLayout->addWidget(d->reviewButton);
    d->reviewBar->setVisible(false);
    mainLayout->addWidget(d->reviewBar);

    d->emptyState = new QWidget;
    auto* emptyLayout = new QVBoxLayout(d->emptyState);
    emptyLayout->setContentsMargins(24, 24, 24, 24);
    emptyLayout->setSpacing(10);
    auto* logo = new QLabel;
    logo->setPixmap(icons::logoClassico(64));
    logo->setAlignment(Qt::AlignCenter);
    d->emptyTitle = new QLabel;
    d->emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    d->emptyTitle->setAlignment(Qt::AlignCenter);
    d->emptyText = new QLabel;
    d->emptyText->setObjectName(QStringLiteral("emptyText"));
    d->emptyText->setAlignment(Qt::AlignCenter);
    d->emptyText->setWordWrap(true);
    d->emptyText->setMaximumWidth(460);
    d->herdrLink = new QPushButton(QStringLiteral("Abrir herdr.dev"));
    d->herdrLink->setObjectName(QStringLiteral("herdrLinkButton"));
    d->herdrLink->setCursor(Qt::PointingHandCursor);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(logo, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(d->emptyTitle);
    emptyLayout->addWidget(d->emptyText);
    emptyLayout->addWidget(d->herdrLink, 0, Qt::AlignHCenter);
    emptyLayout->addStretch(1);
    d->emptyState->setVisible(false);
    mainLayout->addWidget(d->emptyState, 1);

    d->leftPane = new QWidget;
    auto* leftLayout = new QHBoxLayout(d->leftPane);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);
    leftLayout->addWidget(d->sidebar);
    leftLayout->addWidget(d->collapsedStrip);

    d->columns = new ColumnSplitter(Qt::Horizontal);
    d->columns->setObjectName(QStringLiteral("consoleColumns"));
    d->leftIsland = new Island(d->leftPane);
    auto* mainIsland = new Island(main);
    mainIsland->setMinimumWidth(kMainMinWidth);

    d->columns->setHandleWidth(theme::islandGap);
    d->columns->addWidget(d->leftIsland);
    d->columns->addWidget(mainIsland);
    d->columns->setCollapsible(0, false);
    d->columns->setCollapsible(1, false);
    d->columns->setStretchFactor(1, 1);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(theme::islandGap, theme::islandGap, theme::islandGap, theme::islandGap);
    root->setSpacing(0);
    root->addWidget(d->columns);

    d->sidebarWidth = qBound(kMinSidebarWidth, sidebarSettings().value(kSidebarWidthKey, kSidebarWidth).toInt(),
                             kMaxSidebarWidth);
    d->sidebarCollapsed = sidebarSettings().value(kSidebarCollapsedKey, false).toBool();
    d->applySidebarState();
    d->spacesCollapsed = sidebarSettings().value(kSpacesCollapsedKey, false).toBool();
    d->agentsCollapsed = sidebarSettings().value(kAgentsCollapsedKey, false).toBool();
    d->applySections();
    new SplitResizeWatcher(split, [p = d.get()] {
        if (p->sectionsPending)
            p->layoutSections();
    });
    d->columns->setAfterResize([p = d.get()] {
        if (p->columnsPending)
            p->placeColumns();
    });

    auto* toggleShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+B")), this);
    toggleShortcut->setContext(Qt::WidgetWithChildrenShortcut);

    connect(theme::ThemeNotifier::instance(), &theme::ThemeNotifier::fontSizeChanged, this,
            [this] { d->applyFonts(); });
    connect(d->newSpace, &QToolButton::clicked, this, &ConsoleView::newSpaceRequested);
    d->spacesHeader->setOnClick([p = d.get()] { p->toggleSection(true); });
    d->agentsHeader->setOnClick([p = d.get()] { p->toggleSection(false); });
    connect(d->spaceList, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { selectWorkspace(item->data(kIdRole).toString()); });
    connect(d->agentList, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { selectAgent(item->data(kIdRole).toString()); });
    connect(d->tabs, &QTabBar::tabBarClicked, this,
            [this](int index) {
                const QString data = d->tabs->tabData(index).toString();
                if (data == QLatin1String("+")) {
                    QTimer::singleShot(0, this, [this] { d->rebuildTabs(); });
                    emit newAgentRequested(d->workspaceId);
                    return;
                }
                selectAgent(data);
            });
    connect(d->reviewButton, &QPushButton::clicked, this, [this] { emit reviewRequested(d->paneId); });
    connect(d->herdrLink, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl(QStringLiteral("https://herdr.dev"))); });
    connect(expandButton, &QToolButton::clicked, this, [this] { setSidebarCollapsed(false); });
    connect(toggleShortcut, &QShortcut::activated, this, [this] { setSidebarCollapsed(!d->sidebarCollapsed); });
    connect(d->columns, &QSplitter::splitterMoved, this, [this] {
        if (d->sidebarCollapsed)
            return;
        d->sidebarWidth = d->columns->sizes().first();
        QSettings settings = sidebarSettings();
        settings.setValue(kSidebarWidthKey, d->sidebarWidth);
    });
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

void ConsoleView::setSidebarCollapsed(bool collapsed)
{
    if (d->sidebarCollapsed == collapsed)
        return;
    d->sidebarCollapsed = collapsed;
    d->applySidebarState();
    QSettings settings = sidebarSettings();
    settings.setValue(kSidebarCollapsedKey, collapsed);
    emit sidebarCollapsedChanged(collapsed);
}

bool ConsoleView::isSidebarCollapsed() const
{
    return d->sidebarCollapsed;
}

void ConsoleView::setHerdrState(HerdrState state)
{
    d->herdrState = state;
    const bool connected = state == HerdrState::Connected;
    d->tabStrip->setVisible(connected);
    d->views->setVisible(connected);
    d->emptyState->setVisible(!connected);
    d->herdrLink->setVisible(state == HerdrState::NotInstalled);

    if (state == HerdrState::NotInstalled) {
        d->emptyTitle->setText(QStringLiteral("O herdr não está instalado"));
        d->emptyText->setText(QStringLiteral(
            "A Belka mostra os agentes do herdr. Instale o herdr (veja herdr.dev), abra uma sessão com o "
            "comando herdr e volte aqui: a Belka conecta sozinha."));
    } else if (state == HerdrState::NotRunning) {
        d->emptyTitle->setText(QStringLiteral("O herdr não está rodando"));
        d->emptyText->setText(QStringLiteral(
            "Abra uma sessão do herdr num terminal (comando herdr). A Belka conecta sozinha assim que o herdr subir."));
    }
    d->showCurrent();
}

}
