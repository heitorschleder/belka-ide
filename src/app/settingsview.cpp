#include "settingsview.h"

#include "theme.h"

#include "app/importdialog.h"
#include "app/mcpsetup.h"
#include "backend/agentbackend.h"
#include "herdr/herdrclient.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFrame>
#include <QFontMetrics>
#include <QTextOption>
#include <QGuiApplication>
#include <QClipboard>
#include <QKeySequence>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QShowEvent>
#include <QStandardPaths>
#include <QTabBar>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QListWidget>
#include <QScrollArea>
#include <QStackedWidget>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>

namespace belka::app {

namespace settings {

namespace {

constexpr auto kBelka = "belka";
constexpr auto kHerdr = "herdr";

bool isKnownKind(const QString& kind)
{
    return kind == QLatin1String(kBelka) || kind == QLatin1String(kHerdr);
}

}

QString storedBackendKind()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    const QString kind = settings.value(QStringLiteral("backend/kind"), QLatin1String(kBelka)).toString();
    return isKnownKind(kind) ? kind : QLatin1String(kBelka);
}

void setStoredBackendKind(const QString& kind)
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.setValue(QStringLiteral("backend/kind"), kind);
}

QString backendKind()
{
    const QString override = qEnvironmentVariable("BELKA_BACKEND");
    return isKnownKind(override) ? override : storedBackendKind();
}

}

namespace {

constexpr int kMargin = 24;
constexpr int kPageWidth = 760;

constexpr int kSectionsWidth = 200;
constexpr int kSnippetMaxLines = 14;
constexpr int kSnippetTextWidth = 720;
constexpr int kSnippetPadding = 16;
constexpr int kClaudeOutputHeight = 96;
constexpr int kClaudeCheckMs = 5000;
constexpr int kClaudeAddMs = 60000;
constexpr auto kSectionKey = "settings/section";

QWidget* pageTitle(const QString& text, QWidget* parent)
{
    auto* title = new QLabel(text, parent);
    title->setStyleSheet(QStringLiteral("color: #DFE1E5; font-weight: bold; font-size: 14px;"));
    return title;
}

QWidget* withScroll(QWidget* page)
{
    page->setMaximumWidth(kPageWidth);

    auto* row = new QWidget;
    row->setObjectName(QStringLiteral("settingsContent"));
    row->setAttribute(Qt::WA_StyledBackground);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(page, 1);
    layout->addStretch(0);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setObjectName(QStringLiteral("settingsContent"));
    scroll->viewport()->setAttribute(Qt::WA_StyledBackground);
    scroll->setStyleSheet(QStringLiteral("QScrollArea, QWidget#settingsContent { background: #1E2127; border: none; }"));
    scroll->setWidget(row);
    return scroll;
}

int wrappedLineCount(const QString& text, const QFontMetrics& metrics)
{
    int lines = 0;
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        const int wrapped = static_cast<int>(std::ceil(metrics.horizontalAdvance(line) / static_cast<double>(kSnippetTextWidth)));
        lines += qMax(1, wrapped);
    }
    return lines;
}

QPlainTextEdit* snippetBox(const QString& text, QWidget* parent)
{
    auto* box = new QPlainTextEdit(text, parent);
    box->setReadOnly(true);
    box->setFont(theme::monoFont(10));
    box->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    box->setWordWrapMode(QTextOption::WrapAnywhere);
    const QFontMetrics metrics(box->font());
    box->setFixedHeight(metrics.lineSpacing() * qMin(wrappedLineCount(text, metrics), kSnippetMaxLines)
                        + kSnippetPadding);
    box->setStyleSheet(QStringLiteral("QPlainTextEdit { background: #1E1F22; color: #BCBEC4; border: 1px solid #3C3E42; }"));
    return box;
}

QWidget* snippetBlock(const QString& description, const QString& text, QWidget* parent)
{
    auto* block = new QWidget(parent);
    auto* layout = new QVBoxLayout(block);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* label = new QLabel(description, block);
    label->setWordWrap(true);
    layout->addWidget(label);
    layout->addWidget(snippetBox(text, block));

    auto* row = new QHBoxLayout;
    row->addStretch(1);
    auto* copy = new QPushButton(QStringLiteral("Copiar"), block);
    copy->setCursor(Qt::PointingHandCursor);
    QObject::connect(copy, &QPushButton::clicked, copy, [text] { QGuiApplication::clipboard()->setText(text); });
    row->addWidget(copy);
    layout->addLayout(row);
    layout->addStretch(1);
    return block;
}

int storedSection()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    return settings.value(QLatin1String(kSectionKey), 0).toInt();
}

void setStoredSection(int row)
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.setValue(QLatin1String(kSectionKey), row);
}
constexpr int kHerdrWaitMs = 3000;

bool splashEnabled()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    return settings.value(QStringLiteral("appearance/splash"), true).toBool();
}

void setSplashEnabled(bool enabled)
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.setValue(QStringLiteral("appearance/splash"), enabled);
}

void fetchHerdrSnapshot(QObject* parent, std::function<void(const std::optional<herdr::Snapshot>&)> done)
{
    auto* client = new herdr::HerdrClient(parent);
    auto* timer = new QTimer(client);
    timer->setSingleShot(true);
    auto settled = std::make_shared<bool>(false);
    auto settle = [client, done, settled](const std::optional<herdr::Snapshot>& snapshot) {
        if (*settled) {
            return;
        }
        *settled = true;
        client->stop();
        client->deleteLater();
        done(snapshot);
    };
    QObject::connect(client, &herdr::HerdrClient::snapshotChanged, client,
                     [client, settle] { settle(client->snapshot()); });
    QObject::connect(timer, &QTimer::timeout, client, [settle] { settle(std::nullopt); });
    timer->start(kHerdrWaitMs);
    client->start(herdr::HerdrClient::defaultSocketPath());
}

void importFromHerdr(QWidget* dialog, backend::AgentBackend* source, QPushButton* button)
{
    const QString title = QStringLiteral("Importar do herdr");
    const QString idle = button->text();
    button->setEnabled(false);
    button->setText(QStringLiteral("Lendo o herdr…"));

    QPointer<QWidget> guard(dialog);
    QPointer<QPushButton> buttonGuard(button);
    fetchHerdrSnapshot(dialog, [guard, buttonGuard, source, title, idle](const std::optional<herdr::Snapshot>& snapshot) {
        if (buttonGuard) {
            buttonGuard->setText(idle);
            buttonGuard->setEnabled(source->isConnected());
        }
        if (!guard) {
            return;
        }
        if (!snapshot) {
            QMessageBox::information(guard, title, QStringLiteral("herdr não encontrado ou parado: nada a importar."));
            return;
        }
        ImportDialog importer(*snapshot, source, guard);
        importer.exec();
    });
}

QPushButton* makeSegment(const QString& text, QWidget* parent)
{
    auto* button = new QPushButton(text, parent);
    button->setCheckable(true);
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumWidth(96);
    button->setStyleSheet(QStringLiteral(
        "QPushButton { color: #DFE1E5; background: transparent; border: none; border-radius: 4px;"
        " padding: 4px 12px; }"
        "QPushButton:hover:!checked { background: #2E3034; }"
        "QPushButton:checked { background: #2A4371; }"));
    return button;
}

}

SettingsView::SettingsView(QWidget* parent) : SettingsView(nullptr, parent) {}

SettingsView::SettingsView(backend::AgentBackend* backend, QWidget* parent)
    : QWidget(parent), m_backend(backend)
{
    build();
}

void SettingsView::build()
{
    setFont(theme::uiFont(10));
    setObjectName(QStringLiteral("settingsView"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral(
        "#settingsView { background: #1E2127; }"
        "QPushButton { color: #C8CCD4; background: #3C3F41; border: none; border-radius: 4px; padding: 5px 14px; }"
        "QPushButton:hover { background: #4A4E55; }"
        "QPushButton:disabled { color: #7F8691; background: #35383D; }"));

    auto* sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("settingsSidebar"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setFixedWidth(kSectionsWidth);
    sidebar->setStyleSheet(QStringLiteral(
        "QWidget#settingsSidebar { background: #1E2127; }"
        "QLabel#settingsSidebarTitle { color: #DFE1E5; font-size: %1px; font-weight: bold; padding: 8px 12px; }"
        "QWidget#settingsSidebarSeparator { background: %2; }")
                               .arg(theme::px(13))
                               .arg(theme::separator.name()));
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);
    auto* sidebarTitle = new QLabel(QStringLiteral("Configurações"), sidebar);
    sidebarTitle->setObjectName(QStringLiteral("settingsSidebarTitle"));
    sideLayout->addWidget(sidebarTitle);
    auto* separator = new QWidget(sidebar);
    separator->setObjectName(QStringLiteral("settingsSidebarSeparator"));
    separator->setAttribute(Qt::WA_StyledBackground);
    separator->setFixedHeight(1);
    sideLayout->addWidget(separator);

    m_sections = new QListWidget(sidebar);
    m_sections->setFrameShape(QFrame::NoFrame);
    m_sections->setStyleSheet(QStringLiteral(
        "QListWidget { background: #1E2127; color: #C8CCD4; outline: 0; }"
        "QListWidget::item { padding: 6px 12px; background: transparent; }"
        "QListWidget::item:selected { padding: 6px 12px; background: #343B47; color: #FFFFFF; }"));
    sideLayout->addWidget(m_sections, 1);
    m_sections->addItem(QStringLiteral("Aparência"));
    m_sections->addItem(QStringLiteral("Servidor de terminais"));
    m_sections->addItem(QStringLiteral("Agentes e MCP"));

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(withScroll(buildAppearancePage()));
    m_pages->addWidget(withScroll(buildServerPage()));
    m_pages->addWidget(withScroll(buildAgentsPage()));

    connect(m_sections, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pages->setCurrentIndex(row);
        setStoredSection(row);
    });
    m_sections->setCurrentRow(std::clamp(storedSection(), 0, m_sections->count() - 1));

    auto* back = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    back->setContext(Qt::WidgetWithChildrenShortcut);
    connect(back, &QShortcut::activated, this, &SettingsView::backRequested);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(sidebar);
    root->addWidget(m_pages, 1);
}

void SettingsView::showSection(int row)
{
    m_sections->setCurrentRow(std::clamp(row, 0, m_sections->count() - 1));
}

void SettingsView::refresh()
{
    refreshServerStatus();
    refreshClaudeStatus();
    refreshMcpStatus();

    const bool belkaActive = m_backend && m_backend->name() == QLatin1String("belka");
    m_importButton->setVisible(belkaActive);
    m_importButton->setEnabled(belkaActive && m_backend->isConnected());
    m_shutdown->setVisible(m_backend && settings::storedBackendKind() == QLatin1String("belka"));
}

void SettingsView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
    m_sections->setFocus(Qt::OtherFocusReason);
}

QWidget* SettingsView::buildAppearancePage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
    layout->setSpacing(12);
    layout->addWidget(pageTitle(QStringLiteral("Aparência"), page));

    auto* row = new QHBoxLayout;
    auto* label = new QLabel(QStringLiteral("Tamanho da fonte"), page);
    label->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    row->addWidget(label, 1);

    auto* segmented = new QFrame(page);
    segmented->setObjectName(QStringLiteral("segmentedControl"));
    segmented->setStyleSheet(QStringLiteral(
        "QFrame#segmentedControl { border: 1px solid #43454A; border-radius: 4px; }"));
    auto* segmentLayout = new QHBoxLayout(segmented);
    segmentLayout->setContentsMargins(2, 2, 2, 2);
    segmentLayout->setSpacing(2);

    auto* group = new QButtonGroup(page);
    group->setExclusive(true);

    const struct {
        const char* text;
        theme::FontSize size;
    } options[] = {
        {"Pequeno", theme::FontSize::Small},
        {"Médio", theme::FontSize::Medium},
        {"Grande", theme::FontSize::Large},
    };
    for (const auto& option : options) {
        QPushButton* button = makeSegment(QString::fromUtf8(option.text), segmented);
        button->setChecked(theme::fontSize() == option.size);
        const theme::FontSize size = option.size;
        connect(button, &QPushButton::clicked, this, [size] { theme::setFontSize(size); });
        group->addButton(button);
        segmentLayout->addWidget(button);
    }

    row->addWidget(segmented);
    layout->addLayout(row);

    auto* splash = new QCheckBox(QStringLiteral("Mostrar tela de abertura"), page);
    splash->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    splash->setChecked(splashEnabled());
    connect(splash, &QCheckBox::toggled, this, [](bool checked) { setSplashEnabled(checked); });
    layout->addWidget(splash);
    layout->addStretch(1);
    return page;
}

QWidget* SettingsView::buildServerPage()
{
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
    root->setSpacing(12);
    root->addWidget(pageTitle(QStringLiteral("Servidor de terminais"), page));

    const QString stored = settings::storedBackendKind();
    auto* belkaOption = new QRadioButton(QStringLiteral("Belka (servidor próprio)"), page);
    auto* herdrOption = new QRadioButton(QStringLiteral("herdr"), page);
    belkaOption->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    herdrOption->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    belkaOption->setChecked(stored == QLatin1String("belka"));
    herdrOption->setChecked(stored != QLatin1String("belka"));
    root->addWidget(belkaOption);
    root->addWidget(herdrOption);

    auto* hint = new QLabel(QStringLiteral("Vale ao reabrir a Belka."), page);
    hint->setStyleSheet(QStringLiteral("color: #7F8691;"));
    root->addWidget(hint);

    auto* serverRow = new QHBoxLayout;
    m_importButton = new QPushButton(QStringLiteral("Importar do herdr…"), page);
    m_importButton->setCursor(Qt::PointingHandCursor);
    const bool belkaActive = m_backend && m_backend->name() == QLatin1String("belka");
    m_importButton->setVisible(belkaActive);
    m_importButton->setEnabled(belkaActive && m_backend->isConnected());
    if (belkaActive) {
        connect(m_backend, &backend::AgentBackend::connectedChanged, m_importButton,
                [importButton = m_importButton](bool connected) { importButton->setEnabled(connected); });
    }
    connect(m_importButton, &QPushButton::clicked, this, [this] {
        importFromHerdr(this, m_backend, m_importButton);
    });
    serverRow->addWidget(m_importButton);

    m_shutdown = new QPushButton(QStringLiteral("Encerrar servidor"), page);
    m_shutdown->setCursor(Qt::PointingHandCursor);
    m_shutdown->setVisible(m_backend && stored == QLatin1String("belka"));
    connect(m_shutdown, &QPushButton::clicked, this, [this] { confirmShutdown(); });
    serverRow->addWidget(m_shutdown);
    serverRow->addStretch(1);
    root->addLayout(serverRow);

    connect(belkaOption, &QRadioButton::toggled, this, [this, belkaOption](bool) {
        const QString kind = belkaOption->isChecked() ? QStringLiteral("belka") : QStringLiteral("herdr");
        settings::setStoredBackendKind(kind);
        m_shutdown->setVisible(m_backend && kind == QLatin1String("belka"));
    });

    root->addStretch(1);
    return page;
}

QWidget* SettingsView::buildAgentsPage()
{
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
    root->setSpacing(10);
    root->addWidget(pageTitle(QStringLiteral("Agentes e MCP"), page));

    m_serverStatus = new QLabel(page);
    if (m_backend) {
        connect(m_backend, &backend::AgentBackend::connectedChanged, this, [this](bool) { refreshServerStatus(); });
    }
    refreshServerStatus();
    root->addWidget(m_serverStatus);

    m_mcpLine = new QLabel(page);
    m_mcpLine->setWordWrap(true);
    m_mcpLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_mcpLine);

    m_mcpMissing = new QLabel(QStringLiteral("belka-mcp ainda não instalado"), page);
    m_mcpMissing->setStyleSheet(QStringLiteral("color: #E5A23B;"));
    root->addWidget(m_mcpMissing);
    refreshMcpStatus();

    auto* tabBar = new QTabBar(page);
    tabBar->setExpanding(false);
    tabBar->setDrawBase(false);
    tabBar->setStyleSheet(QStringLiteral(
        "QTabBar::tab { background: #262A31; color: #C8CCD4; padding: 6px 14px; }"
        "QTabBar::tab:selected { background: #4A5466; }"));
    auto* panel = new QWidget(page);
    panel->setObjectName(QStringLiteral("snippetTabs"));
    panel->setAttribute(Qt::WA_StyledBackground);
    panel->setStyleSheet(QStringLiteral("QWidget#snippetTabs { border: 1px solid #3C3E42; }"));
    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(10, 10, 10, 10);
    QList<QWidget*> pages;
    const mcp::Launcher launcher = mcp::launcher();
    const auto addPage = [&](const QString& title, QWidget* content) {
        tabBar->addTab(title);
        pages.append(content);
        panelLayout->addWidget(content);
    };
    addPage(QStringLiteral("Claude Code"), buildClaudeTab(panel));
    addPage(QStringLiteral("Codex"), snippetBlock(QStringLiteral("Cole este trecho em ~/.codex/config.toml:"),
                                                  mcp::codexSnippet(launcher), panel));
    addPage(QStringLiteral("Gemini"), snippetBlock(QStringLiteral("Cole este trecho em ~/.gemini/settings.json. Se o arquivo já "
                                                                  "tiver mcpServers, acrescente só o belka dentro dele."),
                                                   mcp::geminiSnippet(launcher), panel));
    const auto showPage = [pages](int index) {
        for (int i = 0; i < pages.size(); ++i)
            pages.at(i)->setVisible(i == index);
    };
    showPage(tabBar->currentIndex());
    connect(tabBar, &QTabBar::currentChanged, panel, showPage);
    root->addWidget(tabBar);
    root->addWidget(panel);

    root->addSpacing(8);
    auto* hooksTitle = new QLabel(QStringLiteral("Hooks do Claude Code (opcional)"), page);
    hooksTitle->setStyleSheet(QStringLiteral("color: #DFE1E5; font-weight: bold;"));
    root->addWidget(hooksTitle);
    root->addWidget(snippetBlock(QStringLiteral("Sem hooks, a Belka lê a tela do terminal. Com estes, o Claude Code "
                                                "avisa a Belka quando pede permissão, termina ou volta a trabalhar. "
                                                "Cole em ~/.claude/settings.json; a Belka não edita arquivos seus."),
                                 mcp::hooksSnippet(), page));

    auto* note = new QLabel(QStringLiteral("O MCP da Belka só funciona dentro de um terminal da Belka, e cada agente "
                                           "só vê o quadro do próprio space."),
                            page);
    note->setProperty("dim", true);
    note->setWordWrap(true);
    root->addWidget(note);
    root->addStretch(1);
    return page;
}

QWidget* SettingsView::buildClaudeTab(QWidget* parent)
{
    QWidget* block = snippetBlock(QStringLiteral("Rode este comando uma vez, ou use Configurar agora. Ele vale "
                                                 "para todos os seus projetos."),
                                  mcp::claudeAddCommandText(mcp::launcher()), parent);
    auto* layout = static_cast<QVBoxLayout*>(block->layout());

    auto* row = new QHBoxLayout;
    m_claudeStatus = new QLabel(QStringLiteral("Verificando…"), block);
    m_configureClaude = new QPushButton(QStringLiteral("Configurar agora"), block);
    m_configureClaude->setCursor(Qt::PointingHandCursor);
    row->addWidget(m_claudeStatus, 1);
    row->addWidget(m_configureClaude);
    layout->insertLayout(layout->count() - 1, row);

    m_claudeOutput = new QPlainTextEdit(block);
    m_claudeOutput->setReadOnly(true);
    m_claudeOutput->setFont(theme::monoFont(10));
    m_claudeOutput->setFixedHeight(kClaudeOutputHeight);
    m_claudeOutput->setVisible(false);
    layout->insertWidget(layout->count() - 1, m_claudeOutput);

    connect(m_configureClaude, &QPushButton::clicked, this, [this] { addClaudeServer(); });
    refreshClaudeStatus();
    return block;
}

void SettingsView::refreshServerStatus()
{
    if (!m_serverStatus)
        return;
    const bool connected = m_backend && m_backend->name() == QLatin1String("belka") && m_backend->isConnected();
    m_serverStatus->setText(connected ? QStringLiteral("Servidor da Belka: conectado")
                                      : QStringLiteral("Servidor da Belka: desconectado"));
    m_serverStatus->setStyleSheet(connected ? QStringLiteral("color: #73BD79;")
                                            : QStringLiteral("color: #8A919C;"));
}

void SettingsView::refreshMcpStatus()
{
    const mcp::Launcher launcher = mcp::launcher();
    m_mcpLine->setText(QStringLiteral("MCP: %1").arg(mcp::commandText(launcher)));
    m_mcpMissing->setVisible(!mcp::isInstalled(launcher));
}

void SettingsView::refreshClaudeStatus()
{
    if (QStandardPaths::findExecutable(QStringLiteral("claude")).isEmpty()) {
        m_claudeStatus->setText(QStringLiteral("Claude Code não encontrado"));
        m_configureClaude->setEnabled(false);
        return;
    }
    m_configureClaude->setEnabled(true);
    m_claudeStatus->setText(QStringLiteral("Verificando…"));
    const QPointer<SettingsView> self(this);
    mcp::runCommand(QStringLiteral("claude"),
                    {QStringLiteral("mcp"), QStringLiteral("get"), QStringLiteral("belka")}, kClaudeCheckMs,
                    [self](const mcp::CommandResult& result) {
                        if (self)
                            self->m_claudeStatus->setText(result.success ? QStringLiteral("Configurado")
                                                                         : QStringLiteral("Não configurado"));
                    });
}

void SettingsView::addClaudeServer()
{
    const QStringList args = mcp::claudeAddArguments(mcp::launcher());
    m_configureClaude->setEnabled(false);
    m_claudeOutput->setPlainText(QStringLiteral("Executando: claude %1").arg(args.join(QLatin1Char(' '))));
    m_claudeOutput->setVisible(true);
    const QPointer<SettingsView> self(this);
    mcp::runCommand(QStringLiteral("claude"), args, kClaudeAddMs, [self](const mcp::CommandResult& result) {
        if (!self)
            return;
        self->m_configureClaude->setEnabled(true);
        self->m_claudeOutput->setPlainText(
            QStringLiteral("Código de saída: %1\n%2").arg(result.exitCode).arg(result.output));
        self->refreshClaudeStatus();
    });
}

void SettingsView::confirmShutdown()
{
    const QString title = QStringLiteral("Encerrar servidor");
    const auto answer = QMessageBox::question(this, title,
                                              QStringLiteral("Todos os terminais do servidor serão encerrados."),
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    QPointer<SettingsView> guard(this);
    m_backend->shutdownServer([guard, title](bool ok, const QString&, const QString& error) {
        if (!ok && guard)
            QMessageBox::warning(guard, title, error);
    });
}

}
