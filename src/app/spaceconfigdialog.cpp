#include "app/spaceconfigdialog.h"

#include "git/worktreediscovery.h"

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

constexpr int kPreviewDelayMs = 300;

QString dialogStyleSheet()
{
    return QStringLiteral("QDialog { background: #191A1C; } QLabel { color: #DFE1E5; }");
}

QString worktreeLabel(const git::DiscoveredWorktree& worktree)
{
    const QFileInfo info(worktree.path);
    const QString task = info.dir().dirName();
    const QString name = task.isEmpty() ? worktree.repoName : task + QStringLiteral(" / ") + worktree.repoName;
    return worktree.branch.isEmpty() ? name : name + QStringLiteral("  ·  ") + worktree.branch;
}

}

struct SpaceConfigDialog::Private {
    QString spaceCwd;
    QStringList agentCwds;
    QPlainTextEdit* patternEdit = nullptr;
    QListWidget* preview = nullptr;
    QTimer previewTimer;
    QFutureWatcher<QList<git::DiscoveredWorktree>>* watcher = nullptr;
    int generation = 0;
};

SpaceConfigDialog::SpaceConfigDialog(const QString& spaceCwd, const QStringList& patterns,
                                     const QStringList& agentCwds, QWidget* parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->spaceCwd = spaceCwd;
    d->agentCwds = agentCwds;
    setWindowTitle(QStringLiteral("Configurar space"));
    setStyleSheet(dialogStyleSheet());
    resize(520, 480);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QStringLiteral("Padrões de pasta das worktrees (uma linha por padrão)")));
    d->patternEdit = new QPlainTextEdit(patterns.join(QLatin1Char('\n')), this);
    d->patternEdit->setPlaceholderText(QStringLiteral(".worktrees/*/*"));
    d->patternEdit->setFixedHeight(96);
    layout->addWidget(d->patternEdit);

    auto* help = new QLabel(QStringLiteral("Relativos à pasta do space; vazio = procurar sozinho."), this);
    help->setWordWrap(true);
    layout->addWidget(help);

    layout->addWidget(new QLabel(QStringLiteral("Worktrees encontradas")));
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
        const int generation = ++d->generation;
        d->watcher = new QFutureWatcher<QList<git::DiscoveredWorktree>>(this);
        connect(d->watcher, &QFutureWatcher<QList<git::DiscoveredWorktree>>::finished, this,
                [this, generation, watcher = d->watcher] {
                    if (generation == d->generation) {
                        d->preview->clear();
                        const auto found = watcher->result();
                        for (const git::DiscoveredWorktree& worktree : found) {
                            auto* item = new QListWidgetItem(worktreeLabel(worktree), d->preview);
                            item->setToolTip(worktree.path);
                        }
                        if (found.isEmpty()) {
                            auto* none = new QListWidgetItem(QStringLiteral("Nenhuma worktree encontrada"), d->preview);
                            none->setFlags(Qt::NoItemFlags);
                        }
                    }
                    watcher->deleteLater();
                });
        d->watcher->setFuture(QtConcurrent::run([spaceCwd = d->spaceCwd, agentCwds = d->agentCwds, current] {
            return git::discoverWorktrees(spaceCwd, current, agentCwds);
        }));
    });
    connect(d->patternEdit, &QPlainTextEdit::textChanged, this, [this] { d->previewTimer.start(); });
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
