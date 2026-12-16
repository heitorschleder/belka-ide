#include "settingsdialog.h"

#include "theme.h"

#include "app/dialogframe.h"
#include "app/importdialog.h"
#include "backend/agentbackend.h"
#include "herdr/herdrclient.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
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

constexpr int kMargin = 20;

constexpr int kSectionsWidth = 180;
constexpr auto kSectionKey = "settings/section";

QWidget* pageTitle(const QString& text, QWidget* parent)
{
    auto* title = new QLabel(text, parent);
    title->setStyleSheet(QStringLiteral("color: #DFE1E5; font-weight: bold; font-size: 14px;"));
    return title;
}

QWidget* withScroll(QWidget* page)
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setWidget(page);
    return scroll;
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

SettingsDialog::SettingsDialog(QWidget* parent) : SettingsDialog(nullptr, parent) {}

SettingsDialog::SettingsDialog(backend::AgentBackend* backend, QWidget* parent)
    : QDialog(parent), m_backend(backend)
{
    build();
}

void SettingsDialog::build()
{
    setWindowTitle(QStringLiteral("Configurações"));
    setFont(theme::uiFont(10));

    m_sections = new QListWidget(this);
    m_sections->setFixedWidth(kSectionsWidth);
    m_sections->setFrameShape(QFrame::NoFrame);
    m_sections->setStyleSheet(QStringLiteral(
        "QListWidget { background: #25272B; color: #C8CCD4; outline: 0; }"
        "QListWidget::item { padding: 8px 14px; }"
        "QListWidget::item:selected { background: #343B47; color: #FFFFFF; }"));
    m_sections->addItem(QStringLiteral("Aparência"));
    m_sections->addItem(QStringLiteral("Servidor de terminais"));

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(withScroll(buildAppearancePage()));
    m_pages->addWidget(withScroll(buildServerPage()));

    connect(m_sections, &QListWidget::currentRowChanged, this, [this](int row) {
        m_pages->setCurrentIndex(row);
        setStoredSection(row);
    });
    m_sections->setCurrentRow(std::clamp(storedSection(), 0, m_sections->count() - 1));

    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    body->addWidget(m_sections);
    body->addWidget(m_pages, 1);

    auto* footer = new QHBoxLayout;
    footer->setContentsMargins(kMargin, 12, kMargin, kMargin);
    footer->addStretch(1);
    auto* close = new QPushButton(QStringLiteral("Fechar"), this);
    close->setObjectName(QStringLiteral("primary"));
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(close);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addLayout(body, 1);
    root->addLayout(footer);

    applyDialogFrame(this, DialogSizing::Resizable, QStringLiteral("settings"));
}

QWidget* SettingsDialog::buildAppearancePage()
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

QWidget* SettingsDialog::buildServerPage()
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
    auto* importButton = new QPushButton(QStringLiteral("Importar do herdr…"), page);
    importButton->setCursor(Qt::PointingHandCursor);
    const bool belkaActive = m_backend && m_backend->name() == QLatin1String("belka");
    importButton->setVisible(belkaActive);
    importButton->setEnabled(belkaActive && m_backend->isConnected());
    if (belkaActive) {
        connect(m_backend, &backend::AgentBackend::connectedChanged, importButton,
                [importButton](bool connected) { importButton->setEnabled(connected); });
    }
    connect(importButton, &QPushButton::clicked, this, [this, importButton] {
        importFromHerdr(this, m_backend, importButton);
    });
    serverRow->addWidget(importButton);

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

void SettingsDialog::confirmShutdown()
{
    const QString title = QStringLiteral("Encerrar servidor");
    const auto answer = QMessageBox::question(this, title,
                                              QStringLiteral("Todos os terminais do servidor serão encerrados."),
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    QPointer<SettingsDialog> guard(this);
    m_backend->shutdownServer([guard, title](bool ok, const QString&, const QString& error) {
        if (!ok && guard)
            QMessageBox::warning(guard, title, error);
    });
}

}
