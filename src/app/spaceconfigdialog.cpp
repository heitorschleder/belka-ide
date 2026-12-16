#include "app/spaceconfigdialog.h"

#include "git/worktreediscovery.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>
#include <QVBoxLayout>

namespace belka::app {

namespace {

constexpr int kPreviewDelayMs = 400;

QString dialogStyleSheet()
{
    return QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; } QCheckBox { color: #DFE1E5; }");
}

QString worktreeLabel(const QString& spaceCwd, const git::DiscoveredWorktree& worktree)
{
    QString label = QDir(spaceCwd).relativeFilePath(worktree.path);
    if (!worktree.branch.isEmpty())
        label += QStringLiteral("  ·  ") + worktree.branch;
    if (worktree.changedFiles > 0)
        label += QStringLiteral("  ·  +%1 alterações").arg(worktree.changedFiles);
    return label;
}

}

struct SpaceConfigDialog::Private {
    QString spaceCwd;
    QPlainTextEdit* patternEdit = nullptr;
    QCheckBox* mainCheckouts = nullptr;
    QLabel* previewTitle = nullptr;
    QListWidget* preview = nullptr;
    QTimer previewTimer;
    QFutureWatcher<QList<git::DiscoveredWorktree>>* watcher = nullptr;
    int generation = 0;
};

SpaceConfigDialog::SpaceConfigDialog(const QString& spaceCwd, const QStringList& patterns, QWidget* parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->spaceCwd = spaceCwd;
    setWindowTitle(QStringLiteral("Configurar space"));
    setStyleSheet(dialogStyleSheet());
    resize(560, 520);

    const QString folder = QFileInfo(spaceCwd).fileName();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QStringLiteral("Padrões de pasta das worktrees (uma linha por padrão)")));
    d->patternEdit = new QPlainTextEdit(patterns.join(QLatin1Char('\n')), this);
    d->patternEdit->setFixedHeight(96);
    layout->addWidget(d->patternEdit);

    auto* help = new QLabel(QStringLiteral("Um padrão por linha, relativo à pasta do space. Exemplo: `.worktrees/*/*`. "
                                           "Vazio: a Belka procura em `.worktrees/` e em `../%1-wt/`.")
                                .arg(folder),
                            this);
    help->setWordWrap(true);
    layout->addWidget(help);

    d->mainCheckouts = new QCheckBox(QStringLiteral("Incluir checkouts principais"), this);
    layout->addWidget(d->mainCheckouts);

    d->previewTitle = new QLabel(QStringLiteral("Worktrees encontradas"), this);
    layout->addWidget(d->previewTitle);
    d->preview = new QListWidget(this);
    layout->addWidget(d->preview, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Salvar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    d->previewTimer.setSingleShot(true);
    d->previewTimer.setInterval(kPreviewDelayMs);
    connect(&d->previewTimer, &QTimer::timeout, this, [this] {
        const QStringList current = this->patterns();
        const bool includeMain = d->mainCheckouts->isChecked();
        const int generation = ++d->generation;
        d->watcher = new QFutureWatcher<QList<git::DiscoveredWorktree>>(this);
        connect(d->watcher, &QFutureWatcher<QList<git::DiscoveredWorktree>>::finished, this,
                [this, generation, watcher = d->watcher] {
                    if (generation == d->generation) {
                        d->preview->clear();
                        const auto found = watcher->result();
                        d->previewTitle->setText(QStringLiteral("Worktrees encontradas (%1)").arg(static_cast<int>(found.size())));
                        for (const git::DiscoveredWorktree& worktree : found) {
                            auto* item = new QListWidgetItem(worktreeLabel(d->spaceCwd, worktree), d->preview);
                            item->setToolTip(worktree.path);
                        }
                        if (found.isEmpty()) {
                            auto* none = new QListWidgetItem(QStringLiteral("Nenhuma worktree encontrada"), d->preview);
                            none->setFlags(Qt::NoItemFlags);
                        }
                    }
                    watcher->deleteLater();
                });
        d->watcher->setFuture(QtConcurrent::run([spaceCwd = d->spaceCwd, current, includeMain] {
            return git::discoverWorktrees(spaceCwd, current, includeMain);
        }));
    });
    connect(d->patternEdit, &QPlainTextEdit::textChanged, this, [this] { d->previewTimer.start(); });
    connect(d->mainCheckouts, &QCheckBox::toggled, this, [this] { d->previewTimer.start(); });
    d->previewTimer.start();
}

SpaceConfigDialog::~SpaceConfigDialog() = default;

QStringList SpaceConfigDialog::patterns() const
{
    QStringList result;
    for (const QString& line : d->patternEdit->toPlainText().split(QLatin1Char('\n'))) {
        const QString pattern = line.trimmed();
        if (!pattern.isEmpty())
            result.append(pattern);
    }
    return result;
}

}
