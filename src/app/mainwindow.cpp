#include "mainwindow.h"

#include "theme.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace belka::app {

namespace {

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
        QLineEdit#search { background: %1; color: %3; border: 1px solid #393B40; border-radius: 4px; padding: 3px 8px; }
        QStatusBar { background: %2; color: %4; border-top: 1px solid #1A1B1E; }
        QStatusBar QLabel { color: %4; padding: 0 8px; }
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

QLabel* makeCounter(const QColor& color, const QString& tooltip)
{
    auto* label = new QLabel(QStringLiteral("<span style='color:%1'>&#9679;</span> 0").arg(hex(color)));
    label->setToolTip(tooltip);
    return label;
}

}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Belka IDE"));
    resize(1400, 900);
    setFont(theme::uiFont());
    setStyleSheet(appStyleSheet());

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

    m_tools = new QStackedWidget;
    m_tools->addWidget(buildPlaceholder(QStringLiteral("Console"), QStringLiteral("Spaces e agentes do herdr")));
    m_tools->addWidget(buildPlaceholder(QStringLiteral("Git"), QStringLiteral("Alterações e diff por agente")));
    m_tools->addWidget(buildPlaceholder(QStringLiteral("Canal"), QStringLiteral("Mensagens entre os agentes")));
    body->addWidget(m_tools, 1);
    outer->addLayout(body, 1);

    setCentralWidget(central);
    buildStatusBar();
    showTool(Tool::Console);
}

void MainWindow::showTool(Tool tool)
{
    const int index = static_cast<int>(tool);
    m_tools->setCurrentIndex(index);
    if (index < m_toolButtons.size())
        m_toolButtons[index]->setChecked(true);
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
    layout->addWidget(makeCounter(theme::statusWorking, QStringLiteral("Agentes trabalhando")));
    layout->addWidget(makeCounter(theme::statusBlocked, QStringLiteral("Agentes bloqueados")));
    layout->addWidget(makeCounter(theme::statusDone, QStringLiteral("Agentes concluídos")));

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
    rail->setFixedWidth(64);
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
    statusBar()->addWidget(m_connectionLabel);
    statusBar()->addPermanentWidget(new QLabel(QStringLiteral("nenhuma worktree")));
}

}
