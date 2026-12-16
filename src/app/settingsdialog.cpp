#include "settingsdialog.h"

#include "theme.h"

#include "backend/agentbackend.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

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
    const QString kind = settings.value(QStringLiteral("backend/kind"), QLatin1String(kHerdr)).toString();
    return isKnownKind(kind) ? kind : QLatin1String(kHerdr);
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

constexpr int kWidth = 420;
constexpr int kHeight = 340;
constexpr int kMargin = 20;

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
    setFixedSize(kWidth, kHeight);
    setFont(theme::uiFont(10));

    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, theme::island);
    setPalette(palette);
    setAutoFillBackground(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
    root->setSpacing(12);

    auto* heading = new QLabel(QStringLiteral("Aparência"), this);
    heading->setStyleSheet(QStringLiteral("color: #DFE1E5; font-weight: bold;"));
    root->addWidget(heading);

    auto* row = new QHBoxLayout;
    auto* label = new QLabel(QStringLiteral("Tamanho da fonte"), this);
    label->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    row->addWidget(label, 1);

    auto* segmented = new QFrame(this);
    segmented->setObjectName(QStringLiteral("segmentedControl"));
    segmented->setStyleSheet(QStringLiteral(
        "QFrame#segmentedControl { border: 1px solid #43454A; border-radius: 4px; }"));
    auto* segmentLayout = new QHBoxLayout(segmented);
    segmentLayout->setContentsMargins(2, 2, 2, 2);
    segmentLayout->setSpacing(2);

    auto* group = new QButtonGroup(this);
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
    root->addLayout(row);
    root->addSpacing(8);

    auto* serverHeading = new QLabel(QStringLiteral("Servidor de terminais"), this);
    serverHeading->setStyleSheet(QStringLiteral("color: #DFE1E5; font-weight: bold;"));
    root->addWidget(serverHeading);

    const QString stored = settings::storedBackendKind();
    auto* belkaOption = new QRadioButton(QStringLiteral("Belka (servidor próprio)"), this);
    auto* herdrOption = new QRadioButton(QStringLiteral("herdr"), this);
    belkaOption->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    herdrOption->setStyleSheet(QStringLiteral("color: #C8CCD4;"));
    belkaOption->setChecked(stored == QLatin1String("belka"));
    herdrOption->setChecked(stored != QLatin1String("belka"));
    root->addWidget(belkaOption);
    root->addWidget(herdrOption);

    auto* hint = new QLabel(QStringLiteral("Vale ao reabrir a Belka."), this);
    hint->setStyleSheet(QStringLiteral("color: #7F8691;"));
    root->addWidget(hint);

    m_shutdown = new QPushButton(QStringLiteral("Encerrar servidor"), this);
    m_shutdown->setCursor(Qt::PointingHandCursor);
    m_shutdown->setVisible(m_backend && stored == QLatin1String("belka"));
    connect(m_shutdown, &QPushButton::clicked, this, [this] { confirmShutdown(); });
    auto* shutdownRow = new QHBoxLayout;
    shutdownRow->addWidget(m_shutdown);
    shutdownRow->addStretch(1);
    root->addLayout(shutdownRow);

    connect(belkaOption, &QRadioButton::toggled, this, [this, belkaOption](bool) {
        const QString kind = belkaOption->isChecked() ? QStringLiteral("belka") : QStringLiteral("herdr");
        settings::setStoredBackendKind(kind);
        m_shutdown->setVisible(m_backend && kind == QLatin1String("belka"));
    });

    root->addStretch(1);

    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    auto* close = new QPushButton(QStringLiteral("Fechar"), this);
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(close);
    root->addLayout(footer);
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
