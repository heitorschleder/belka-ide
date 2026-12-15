#include "settingsdialog.h"

#include "theme.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace belka::app {

namespace {

constexpr int kWidth = 420;
constexpr int kHeight = 220;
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

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent)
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
    root->addStretch(1);

    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    auto* close = new QPushButton(QStringLiteral("Fechar"), this);
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(close);
    root->addLayout(footer);
}

}
