#include "gittoolview.h"

#include "diff/sidebysidediffview.h"
#include "diff/unifieddiffview.h"
#include "git/documentbuilder.h"
#include "git/repository.h"
#include "icons.h"
#include "theme.h"

#include <QButtonGroup>
#include <QCursor>
#include <QFontMetrics>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QPushButton>
#include <QResizeEvent>
#include <QSet>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <algorithm>

namespace belka::app {

namespace {

constexpr int kSideView = 0;
constexpr int kUnifiedView = 1;
constexpr int kMessageView = 2;
constexpr int kNameColumn = 0;
constexpr int kStatsColumn = 1;
constexpr int kPathRole = Qt::UserRole;
constexpr int kRowHeight = 26;

const QColor kAddedColor{0x73, 0xBD, 0x79};
const QColor kRemovedColor{0xE0, 0x6C, 0x75};
const QColor kIconColor{0xC9, 0xCB, 0xD1};
const QColor kIconDisabledColor{0x5A, 0x5D, 0x63};
const QColor kBranchIconColor{0x9D, 0xA0, 0xA8};

QString hex(const QColor& color)
{
    return color.name(QColor::HexRgb);
}

QString gitToolStyleSheet()
{
    return QStringLiteral(R"(
        QWidget#gitTool, QWidget#gitDiffArea { background: %1; }
        QWidget#gitSidebar { background: %2; }
        QWidget#gitSeparator { background: #2C3038; }
        QLabel { color: %3; }
        QLabel[dim="true"] { color: %4; }
        QLabel#gitTab { background: %1; color: %3; border-bottom: 2px solid %6; padding: 0 12px; }
        QPushButton#targetButton { background: transparent; color: %3; border: 1px solid #43454A; border-radius: 10px; padding: 2px 10px; }
        QPushButton#targetButton:checked { background: %6; border-color: %6; color: white; }
        QPushButton#footerButton { background: %6; color: white; border: none; border-radius: 4px; padding: 5px 12px; }
        QPushButton#footerButton:disabled { background: #393B40; color: %4; }
        QPushButton#approveButton { background: transparent; color: #73BD79; border: 1px solid #73BD79; border-radius: 4px; padding: 5px 12px; }
        QWidget#gitDiffArea QPushButton { background: %2; color: %3; border: 1px solid #393B40; border-radius: 4px; padding: 3px 10px; }
        QWidget#gitDiffArea QPushButton:hover { background: #393B40; }
        QWidget#gitDiffArea QPushButton:checked { background: %5; }
        QWidget#gitDiffArea QPushButton:disabled { color: #4E5157; }
        QWidget#gitDiffArea QPushButton[iconButton="true"] { background: transparent; border: none; border-radius: 4px; padding: 0; }
        QWidget#gitDiffArea QPushButton[iconButton="true"]:hover { background: #393B40; }
        QWidget#gitDiffArea QPushButton[segment="left"] { border-top-right-radius: 0; border-bottom-right-radius: 0; border-color: #43454A; padding: 2px 10px; }
        QWidget#gitDiffArea QPushButton[segment="right"] { border-top-left-radius: 0; border-bottom-left-radius: 0; border-left: none; border-color: #43454A; padding: 2px 10px; }
        QWidget#gitDiffArea QPushButton[segment]:checked { background: #43454A; color: %3; }
        QTreeWidget#gitTree { background: %2; color: %3; border: none; }
        QTreeWidget#gitTree::item:selected { background: %7; }
        QTreeWidget#gitTree::indicator { width: 14px; height: 14px; border: 1px solid #5A5D63; border-radius: 3px; background: transparent; }
        QTreeWidget#gitTree::indicator:checked { background: %6; border-color: %6; }
    )")
        .arg(hex(theme::editorBackground), hex(theme::panelBackground), hex(theme::text), hex(theme::textDim),
             hex(theme::tabActive), hex(theme::accent), hex(theme::sidebarSelection));
}

QLabel* makeLabel(const QString& text, bool dim = false)
{
    auto* label = new QLabel(text);
    if (dim)
        label->setProperty("dim", true);
    return label;
}

QPushButton* makeButton(const QString& text, const QString& name, bool checkable = false)
{
    auto* button = new QPushButton(text);
    button->setObjectName(name);
    button->setCheckable(checkable);
    return button;
}

QIcon stateIcon(icons::Icon which, int size)
{
    QIcon result;
    result.addPixmap(icons::icon(which, kIconColor, size).pixmap(size), QIcon::Normal);
    result.addPixmap(icons::icon(which, kIconDisabledColor, size).pixmap(size), QIcon::Disabled);
    return result;
}

QPushButton* makeIconButton(icons::Icon which, const QString& name, const QString& tooltip)
{
    auto* button = makeButton(QString(), name);
    button->setProperty("iconButton", true);
    button->setIcon(stateIcon(which, 16));
    button->setIconSize(QSize(16, 16));
    button->setFixedSize(28, 28);
    button->setToolTip(tooltip);
    return button;
}

QWidget* makeSeparator(QWidget* parent)
{
    auto* line = new QWidget(parent);
    line->setObjectName(QStringLiteral("gitSeparator"));
    line->setAttribute(Qt::WA_StyledBackground);
    line->setFixedHeight(1);
    return line;
}

QString statsText(const git::FileChange& change)
{
    return QStringLiteral("<span style='color:%1'>+%2</span> <span style='color:%3'>−%4</span>")
        .arg(hex(kAddedColor), QString::number(change.additions), hex(kRemovedColor),
             QString::number(change.deletions));
}


constexpr int kMaxSideLines = 5000;
constexpr int kTargetPillWidth = 140;
constexpr int kLeftTextMargin = 8;

struct TargetResult {
    bool opened = false;
    QString error;
    QString branch;
    QString shortBase;
    QList<git::FileChange> changes;
};

struct FileResult {
    QString error;
    bool binary = false;
    int lines = 0;
    diff::DiffDocument document;
};

TargetResult loadTarget(const QString& worktree, const QString& baseRef)
{
    TargetResult result;
    QString error;
    auto repo = git::Repository::open(worktree, &error);
    if (!repo) {
        result.error = error;
        return result;
    }
    result.opened = true;
    result.branch = repo->currentBranch();
    if (const auto base = repo->mergeBase(baseRef))
        result.shortBase = base->left(7);
    error.clear();
    result.changes = repo->changes(baseRef, &error);
    result.error = error;
    return result;
}

FileResult loadFileDiff(const QString& worktree, const QString& baseRef, const QString& path)
{
    FileResult result;
    QString error;
    auto repo = git::Repository::open(worktree, &error);
    if (!repo) {
        result.error = error.isEmpty() ? QStringLiteral("Repositório indisponível") : error;
        return result;
    }
    const auto fileDiff = repo->fileDiff(baseRef, path, &error);
    if (!fileDiff) {
        result.error = error.isEmpty() ? QStringLiteral("Arquivo indisponível") : error;
        return result;
    }
    if (fileDiff->change.binary) {
        result.binary = true;
        return result;
    }
    diff::DiffDocument document = git::toDocument(*fileDiff);
    result.lines = qMax(document.leftLines.size(), document.rightLines.size());
    if (result.lines > kMaxSideLines)
        return result;
    result.document = std::move(document);
    return result;
}

class ElidedLabel : public QLabel {
public:
    explicit ElidedLabel(QWidget* parent) : QLabel(parent)
    {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

    void setFullText(const QString& text)
    {
        fullText = text;
        setToolTip(text);
        refreshElision();
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QLabel::resizeEvent(event);
        refreshElision();
    }

private:
    void refreshElision()
    {
        QLabel::setText(fontMetrics().elidedText(fullText, Qt::ElideMiddle, contentsRect().width()));
    }

    QString fullText;
};

class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent) : QLayout(parent)
    {
        setContentsMargins(0, 0, 0, 0);
    }

    ~FlowLayout() override
    {
        while (QLayoutItem* item = takeAt(0))
            delete item;
    }

    void addItem(QLayoutItem* item) override { items.append(item); }
    int count() const override { return items.size(); }
    QLayoutItem* itemAt(int index) const override { return items.value(index); }

    QLayoutItem* takeAt(int index) override
    {
        return index >= 0 && index < items.size() ? items.takeAt(index) : nullptr;
    }

    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return layoutHeight(QRect(0, 0, width, 0), true); }

    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        layoutHeight(rect, false);
    }

    QSize sizeHint() const override { return minimumSize(); }

    QSize minimumSize() const override
    {
        QSize size;
        for (const QLayoutItem* item : items)
            size = size.expandedTo(item->minimumSize());
        const QMargins m = contentsMargins();
        return size + QSize(m.left() + m.right(), m.top() + m.bottom());
    }

private:
    int layoutHeight(const QRect& rect, bool testOnly) const
    {
        const int gap = spacing() < 0 ? 6 : spacing();
        int x = rect.x();
        int y = rect.y();
        int lineHeight = 0;
        for (QLayoutItem* item : items) {
            const QSize hint = item->sizeHint();
            if (x + hint.width() > rect.right() && lineHeight > 0) {
                x = rect.x();
                y += lineHeight + gap;
                lineHeight = 0;
            }
            if (!testOnly)
                item->setGeometry(QRect(QPoint(x, y), hint));
            x += hint.width() + gap;
            lineHeight = qMax(lineHeight, hint.height());
        }
        return y + lineHeight - rect.y();
    }

    QList<QLayoutItem*> items;
};

}

struct GitToolView::Private {
    explicit Private(GitToolView* owner) : q(owner) {}

    GitToolView* q;
    QList<ReviewTarget> targets;
    QList<QPushButton*> targetButtons;
    QHash<QString, QSet<QString>> reviewed;
    QString currentPane;
    QString currentFile;
    QString branch;
    QString shortBase;
    bool documentShown = false;
    bool loading = false;
    int targetGeneration = 0;
    int fileGeneration = 0;

    FlowLayout* targetLayout = nullptr;
    QButtonGroup* targetGroup = nullptr;
    ElidedLabel* branchLabel = nullptr;
    QLabel* worktreeLabel = nullptr;
    QTreeWidget* tree = nullptr;
    QLabel* tabLabel = nullptr;
    QLabel* pathLabel = nullptr;
    QLabel* fileCountLabel = nullptr;
    QLabel* chunkLabel = nullptr;
    QLabel* messageLabel = nullptr;
    QLabel* pendingLabel = nullptr;
    QPushButton* sendButton = nullptr;
    QPushButton* prevChunkButton = nullptr;
    QPushButton* nextChunkButton = nullptr;
    QPushButton* prevFileButton = nullptr;
    QPushButton* nextFileButton = nullptr;
    QPushButton* sideButton = nullptr;
    QPushButton* markButton = nullptr;
    QStackedWidget* stack = nullptr;
    diff::SideBySideDiffView* sideView = nullptr;
    diff::UnifiedDiffView* unifiedView = nullptr;

    const ReviewTarget* findTarget(const QString& paneId) const
    {
        for (const auto& target : targets)
            if (target.paneId == paneId)
                return &target;
        return nullptr;
    }

    const ReviewTarget* currentTarget() const
    {
        return findTarget(currentPane);
    }

    void rebuildTargetButtons()
    {
        while (QLayoutItem* item = targetLayout->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        targetButtons.clear();
        for (const auto& target : targets) {
            auto* button = makeButton(QString(), QStringLiteral("targetButton"), true);
            button->setText(button->fontMetrics().elidedText(target.name, Qt::ElideMiddle, kTargetPillWidth));
            button->setToolTip(target.name);
            button->setProperty("paneId", target.paneId);
            targetGroup->addButton(button);
            button->setChecked(target.paneId == currentPane);
            targetLayout->addWidget(button);
            targetButtons.append(button);
            QObject::connect(button, &QPushButton::clicked, q, [this, paneId = target.paneId] {
                if (paneId != currentPane)
                    openTarget(paneId, false);
            });
        }
    }

    void updateBranch()
    {
        const ReviewTarget* target = currentTarget();
        if (!target) {
            branchLabel->setFullText(QString());
            worktreeLabel->clear();
            return;
        }
        branchLabel->setFullText(QStringLiteral("%1 → %2").arg(branch, target->baseRef));
        worktreeLabel->setText(target->worktree);
    }

    void showLoading()
    {
        const QSignalBlocker blocker(tree);
        tree->clear();
        auto* item = new QTreeWidgetItem(tree);
        item->setText(kNameColumn, QStringLiteral("Carregando…"));
        item->setFlags(Qt::NoItemFlags);
        item->setForeground(kNameColumn, theme::textDim);
    }

    void openTarget(const QString& paneId, bool keepFile)
    {
        const ReviewTarget* target = findTarget(paneId);
        if (!target)
            return;

        const QString previousFile = keepFile ? currentFile : QString();
        const bool changed = paneId != currentPane;
        currentPane = paneId;
        for (QPushButton* button : targetButtons)
            button->setChecked(button->property("paneId").toString() == paneId);

        const int generation = ++targetGeneration;
        branch = QStringLiteral("…");
        shortBase.clear();
        currentFile.clear();
        loading = true;
        updateBranch();
        showLoading();
        updateControls();
        if (changed)
            emit q->currentTargetChanged(paneId);

        auto* watcher = new QFutureWatcher<TargetResult>(q);
        QObject::connect(watcher, &QFutureWatcher<TargetResult>::finished, q,
                         [this, watcher, generation, previousFile] {
                             if (generation == targetGeneration)
                                 applyTarget(watcher->result(), previousFile);
                             watcher->deleteLater();
                         });
        const QString worktree = target->worktree;
        const QString baseRef = target->baseRef;
        watcher->setFuture(QtConcurrent::run([worktree, baseRef] { return loadTarget(worktree, baseRef); }));
    }

    void applyTarget(const TargetResult& result, const QString& previousFile)
    {
        loading = false;
        branch = result.opened ? result.branch : QStringLiteral("—");
        shortBase = result.shortBase;
        updateBranch();
        populateTree(result.changes);
        currentFile.clear();
        if (!result.opened || !result.error.isEmpty())
            showMessage(result.error.isEmpty() ? QStringLiteral("Repositório indisponível") : result.error);
        else if (result.changes.isEmpty())
            showMessage(QStringLiteral("Nenhuma alteração"));
        else
            selectRow(std::max(0, rowOf(previousFile)));
        updateControls();
    }

    void clear()
    {
        currentPane.clear();
        currentFile.clear();
        shortBase.clear();
        branch.clear();
        ++targetGeneration;
        loading = false;
        populateTree({});
        updateBranch();
        showMessage(QStringLiteral("Nenhuma alteração"));
        updateControls();
    }

    void populateTree(const QList<git::FileChange>& changes)
    {
        const QSignalBlocker blocker(tree);
        tree->clear();
        const QSet<QString> files = reviewed.value(currentPane);
        for (const auto& change : changes) {
            auto* item = new QTreeWidgetItem(tree);
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setText(kNameColumn, change.path);
            item->setData(kNameColumn, kPathRole, change.path);
            item->setCheckState(kNameColumn, files.contains(change.path) ? Qt::Checked : Qt::Unchecked);
            item->setSizeHint(kNameColumn, QSize(0, kRowHeight));
            item->setSizeHint(kStatsColumn, QSize(0, kRowHeight));
            if (change.kind == git::ChangeKind::Added || change.kind == git::ChangeKind::Untracked)
                item->setForeground(kNameColumn, kAddedColor);
            if (change.kind == git::ChangeKind::Deleted) {
                QFont font = item->font(kNameColumn);
                font.setStrikeOut(true);
                item->setFont(kNameColumn, font);
                item->setForeground(kNameColumn, theme::textDim);
            }
            tree->setItemWidget(item, kStatsColumn, makeLabel(statsText(change)));
        }
    }

    int rowOf(const QString& path) const
    {
        if (path.isEmpty())
            return -1;
        for (int row = 0; row < tree->topLevelItemCount(); ++row)
            if (tree->topLevelItem(row)->data(kNameColumn, kPathRole).toString() == path)
                return row;
        return -1;
    }

    int currentRow() const
    {
        return tree->indexOfTopLevelItem(tree->currentItem());
    }

    void selectRow(int row)
    {
        QTreeWidgetItem* item = tree->topLevelItem(row);
        if (!item)
            return;
        {
            const QSignalBlocker blocker(tree);
            tree->setCurrentItem(item);
        }
        tree->scrollToItem(item);
        loadFile(item->data(kNameColumn, kPathRole).toString());
    }

    void stepFile(int step)
    {
        const int row = currentRow();
        const int target = row + step;
        if (row >= 0 && target >= 0 && target < tree->topLevelItemCount())
            selectRow(target);
    }

    void advanceToUnreviewed()
    {
        const QSet<QString> files = reviewed.value(currentPane);
        for (int row = currentRow() + 1; row < tree->topLevelItemCount(); ++row) {
            if (!files.contains(tree->topLevelItem(row)->data(kNameColumn, kPathRole).toString())) {
                selectRow(row);
                return;
            }
        }
    }

    void toggleReviewed()
    {
        QTreeWidgetItem* item = tree->currentItem();
        if (!item)
            return;
        const bool marked = item->checkState(kNameColumn) != Qt::Checked;
        item->setCheckState(kNameColumn, marked ? Qt::Checked : Qt::Unchecked);
        if (marked)
            advanceToUnreviewed();
        updateControls();
    }

    void loadFile(const QString& path)
    {
        currentFile = path;
        const int fileGen = ++fileGeneration;
        const int targetGen = targetGeneration;
        const ReviewTarget* target = currentTarget();
        if (!target || path.isEmpty()) {
            showMessage(QStringLiteral("Nenhuma alteração"));
            updateControls();
            return;
        }

        updateControls();
        const QString worktree = target->worktree;
        const QString baseRef = target->baseRef;
        auto* watcher = new QFutureWatcher<FileResult>(q);
        QObject::connect(watcher, &QFutureWatcher<FileResult>::finished, q,
                         [this, watcher, targetGen, fileGen] {
                             if (targetGen == targetGeneration && fileGen == fileGeneration)
                                 applyFile(watcher->result());
                             watcher->deleteLater();
                         });
        watcher->setFuture(QtConcurrent::run([worktree, baseRef, path] { return loadFileDiff(worktree, baseRef, path); }));
    }

    void applyFile(const FileResult& result)
    {
        if (!result.error.isEmpty()) {
            showMessage(result.error);
        } else if (result.binary) {
            showMessage(QStringLiteral("Arquivo binário"));
        } else if (result.lines > kMaxSideLines) {
            showMessage(QStringLiteral("Arquivo grande demais para o diff lado a lado (%1 linhas)").arg(result.lines));
        } else {
            sideView->setDocument(result.document);
            unifiedView->setDocument(result.document);
            documentShown = true;
            showDocument();
            if (!result.document.chunks.isEmpty()) {
                sideView->goToChunk(0);
                unifiedView->goToChunk(0);
            }
        }
        updateControls();
    }

    void showMessage(const QString& text)
    {
        documentShown = false;
        messageLabel->setText(text);
        stack->setCurrentIndex(kMessageView);
    }

    bool sideActive() const
    {
        return sideButton->isChecked();
    }

    void showDocument()
    {
        stack->setCurrentIndex(sideActive() ? kSideView : kUnifiedView);
    }

    void showMode()
    {
        if (documentShown)
            showDocument();
        updateControls();
    }

    int chunkCount() const
    {
        return sideActive() ? sideView->chunkCount() : unifiedView->chunkCount();
    }

    int currentChunk() const
    {
        return sideActive() ? sideView->currentChunk() : unifiedView->currentChunk();
    }

    void stepChunk(int step)
    {
        if (sideActive()) {
            if (step > 0)
                sideView->nextChunk();
            else
                sideView->previousChunk();
        } else {
            if (step > 0)
                unifiedView->nextChunk();
            else
                unifiedView->previousChunk();
        }
    }

    void nextChunkOrFile()
    {
        if (documentShown && currentChunk() < chunkCount() - 1)
            stepChunk(1);
        else
            stepFile(1);
    }

    void previousChunk()
    {
        if (documentShown && currentChunk() > 0)
            stepChunk(-1);
    }

    void updateControls()
    {
        const ReviewTarget* target = currentTarget();
        const int count = loading ? 0 : tree->topLevelItemCount();
        const int row = loading ? -1 : currentRow();

        if (!target)
            tabLabel->setText(QStringLiteral("Revisão"));
        else if (currentFile.isEmpty())
            tabLabel->setText(QStringLiteral("Revisão: %1").arg(target->name));
        else
            tabLabel->setText(QStringLiteral("Revisão: %1 · %2").arg(target->name, currentFile));

        if (currentFile.isEmpty())
            pathLabel->clear();
        else if (shortBase.isEmpty())
            pathLabel->setText(currentFile);
        else
            pathLabel->setText(QStringLiteral("%1 · base %2").arg(currentFile, shortBase));

        fileCountLabel->setText(QStringLiteral("%1/%2 arquivos").arg(row < 0 ? 0 : row + 1).arg(count));
        prevFileButton->setEnabled(row > 0);
        nextFileButton->setEnabled(row >= 0 && row < count - 1);
        markButton->setEnabled(row >= 0);
        nextChunkButton->setEnabled(row >= 0);
        prevChunkButton->setEnabled(documentShown && currentChunk() > 0);

        if (!documentShown)
            chunkLabel->clear();
        else if (chunkCount() == 0)
            chunkLabel->setText(QStringLiteral("Sem diferenças"));
        else
            chunkLabel->setText(QStringLiteral("Diferença %1 de %2").arg(currentChunk() + 1).arg(chunkCount()));
    }
};

GitToolView::GitToolView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>(this))
{
    setObjectName(QStringLiteral("gitTool"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(gitToolStyleSheet());

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("gitSidebar"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setFixedWidth(320);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    auto* header = new QWidget(sidebar);
    auto* headerLayout = new QVBoxLayout(header);
    headerLayout->setContentsMargins(12, 10, 12, 10);
    headerLayout->setSpacing(8);

    auto* title = makeLabel(QStringLiteral("Alterações"));
    QFont titleFont = theme::uiFont();
    titleFont.setBold(true);
    title->setFont(titleFont);
    headerLayout->addWidget(title);

    auto* targetBar = new QWidget(header);
    d->targetLayout = new FlowLayout(targetBar);
    d->targetLayout->setSpacing(6);
    headerLayout->addWidget(targetBar);
    d->targetGroup = new QButtonGroup(this);
    d->targetGroup->setExclusive(true);

    d->branchLabel = new ElidedLabel(header);
    d->worktreeLabel = makeLabel(QString(), true);
    d->worktreeLabel->setWordWrap(true);
    auto* branchRow = new QHBoxLayout;
    branchRow->setSpacing(6);
    auto* branchIcon = makeLabel(QString());
    branchIcon->setPixmap(icons::icon(icons::Icon::Branch, kBranchIconColor, 14).pixmap(14));
    branchRow->addWidget(branchIcon);
    branchRow->addWidget(d->branchLabel, 1);
    headerLayout->addLayout(branchRow);
    headerLayout->addWidget(d->worktreeLabel);
    sideLayout->addWidget(header);
    sideLayout->addWidget(makeSeparator(sidebar));

    d->tree = new QTreeWidget(sidebar);
    d->tree->setObjectName(QStringLiteral("gitTree"));
    d->tree->setColumnCount(2);
    d->tree->setHeaderHidden(true);
    d->tree->setRootIsDecorated(false);
    d->tree->setSelectionMode(QAbstractItemView::SingleSelection);
    d->tree->header()->setStretchLastSection(false);
    d->tree->header()->setSectionResizeMode(kNameColumn, QHeaderView::Stretch);
    d->tree->header()->setSectionResizeMode(kStatsColumn, QHeaderView::ResizeToContents);
    sideLayout->addWidget(d->tree, 1);
    sideLayout->addWidget(makeSeparator(sidebar));

    auto* footerArea = new QWidget(sidebar);
    auto* footerLayout = new QVBoxLayout(footerArea);
    footerLayout->setContentsMargins(12, 10, 12, 10);
    footerLayout->setSpacing(8);
    d->pendingLabel = makeLabel(QStringLiteral("Comentários pendentes: 0"));
    footerLayout->addWidget(d->pendingLabel);

    auto* footer = new QHBoxLayout;
    auto* sendButton = makeButton(QStringLiteral("Enviar revisão (0)"), QStringLiteral("footerButton"));
    d->sendButton = sendButton;
    sendButton->setEnabled(false);
    auto* approveButton = makeButton(QStringLiteral("Aprovar"), QStringLiteral("approveButton"));
    footer->addWidget(sendButton);
    footer->addWidget(approveButton);
    footerLayout->addLayout(footer);
    sideLayout->addWidget(footerArea);
    layout->addWidget(sidebar);

    auto* diffArea = new QWidget(this);
    diffArea->setObjectName(QStringLiteral("gitDiffArea"));
    diffArea->setAttribute(Qt::WA_StyledBackground);
    auto* areaLayout = new QVBoxLayout(diffArea);
    areaLayout->setContentsMargins(0, 0, 0, 0);
    areaLayout->setSpacing(4);

    d->tabLabel = makeLabel(QString());
    d->tabLabel->setObjectName(QStringLiteral("gitTab"));
    d->tabLabel->setFixedHeight(30);
    areaLayout->addWidget(d->tabLabel);

    d->prevChunkButton = makeIconButton(icons::Icon::ArrowUp, QStringLiteral("prevChunkButton"), QStringLiteral("Diferença anterior"));
    d->nextChunkButton = makeIconButton(icons::Icon::ArrowDown, QStringLiteral("nextChunkButton"), QStringLiteral("Próxima diferença"));
    d->prevFileButton = makeIconButton(icons::Icon::ArrowLeft, QStringLiteral("prevFileButton"), QStringLiteral("Arquivo anterior"));
    d->nextFileButton = makeIconButton(icons::Icon::ArrowRight, QStringLiteral("nextFileButton"), QStringLiteral("Próximo arquivo"));
    d->fileCountLabel = makeLabel(QString());
    d->chunkLabel = makeLabel(QString());
    d->sideButton = makeButton(QStringLiteral("Lado a lado"), QStringLiteral("sideButton"), true);
    d->sideButton->setProperty("segment", QStringLiteral("left"));
    auto* unifiedButton = makeButton(QStringLiteral("Unificado"), QStringLiteral("unifiedButton"), true);
    unifiedButton->setProperty("segment", QStringLiteral("right"));
    d->markButton = makeButton(QStringLiteral("Marcar como revisado"), QStringLiteral("markReviewedButton"));
    d->markButton->setIcon(stateIcon(icons::Icon::Check, 14));
    d->markButton->setIconSize(QSize(14, 14));

    auto* modeGroup = new QButtonGroup(diffArea);
    modeGroup->addButton(d->sideButton);
    modeGroup->addButton(unifiedButton);
    d->sideButton->setChecked(true);

    auto* bar = new QHBoxLayout;
    bar->setContentsMargins(8, 0, 8, 0);
    bar->setSpacing(4);
    bar->addWidget(d->prevChunkButton);
    bar->addWidget(d->nextChunkButton);
    bar->addWidget(d->prevFileButton);
    bar->addWidget(d->nextFileButton);
    bar->addWidget(d->fileCountLabel);
    bar->addWidget(d->chunkLabel);
    bar->addSpacing(12);
    bar->addWidget(d->sideButton);
    bar->addWidget(unifiedButton);
    bar->addStretch(1);
    bar->addWidget(d->markButton);
    areaLayout->addLayout(bar);

    d->pathLabel = makeLabel(QString(), true);
    d->pathLabel->setContentsMargins(8, 0, 8, 0);
    areaLayout->addWidget(d->pathLabel);

    d->stack = new QStackedWidget(diffArea);
    d->sideView = new diff::SideBySideDiffView(d->stack);
    d->unifiedView = new diff::UnifiedDiffView(d->stack);
    d->messageLabel = makeLabel(QString());
    d->messageLabel->setObjectName(QStringLiteral("gitMessage"));
    d->messageLabel->setAlignment(Qt::AlignCenter);
    d->messageLabel->setWordWrap(true);
    d->stack->addWidget(d->sideView);
    d->stack->addWidget(d->unifiedView);
    d->stack->addWidget(d->messageLabel);
    areaLayout->addWidget(d->stack, 1);
    layout->addWidget(diffArea, 1);

    auto requestComment = [this](int line) {
        const QStringList& lines = d->sideView->document().rightLines;
        emit commentRequested(d->currentFile, line, line >= 0 && line < lines.size() ? lines.at(line) : QString(), QCursor::pos());
    };
    connect(d->sideView, &diff::SideBySideDiffView::addCommentRequested, this, requestComment);
    connect(d->unifiedView, &diff::UnifiedDiffView::addCommentRequested, this, requestComment);
    connect(d->sideView, &diff::SideBySideDiffView::currentChunkChanged, this, [this] { d->updateControls(); });
    connect(d->unifiedView, &diff::UnifiedDiffView::currentChunkChanged, this, [this] { d->updateControls(); });
    connect(d->tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current) {
        const QString path = current ? current->data(kNameColumn, kPathRole).toString() : QString();
        if (!path.isEmpty())
            d->loadFile(path);
    });
    connect(d->tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
        if (column != kNameColumn)
            return;
        QSet<QString>& files = d->reviewed[d->currentPane];
        const QString path = item->data(kNameColumn, kPathRole).toString();
        if (item->checkState(kNameColumn) == Qt::Checked)
            files.insert(path);
        else
            files.remove(path);
    });
    connect(d->prevFileButton, &QPushButton::clicked, this, [this] { d->stepFile(-1); });
    connect(d->nextFileButton, &QPushButton::clicked, this, [this] { d->stepFile(1); });
    connect(d->prevChunkButton, &QPushButton::clicked, this, [this] { d->previousChunk(); });
    connect(d->nextChunkButton, &QPushButton::clicked, this, [this] { d->nextChunkOrFile(); });
    connect(d->sideButton, &QPushButton::clicked, this, [this] { d->showMode(); });
    connect(unifiedButton, &QPushButton::clicked, this, [this] { d->showMode(); });
    connect(d->markButton, &QPushButton::clicked, this, [this] { d->toggleReviewed(); });
    connect(sendButton, &QPushButton::clicked, this, [this] { emit sendReviewRequested(d->currentPane); });
    connect(approveButton, &QPushButton::clicked, this, [this] { emit approveRequested(d->currentPane); });

    d->updateControls();
}

GitToolView::~GitToolView() = default;

void GitToolView::setTargets(const QList<ReviewTarget>& targets)
{
    const auto sameTargets = [](const QList<ReviewTarget>& a, const QList<ReviewTarget>& b) {
        if (a.size() != b.size())
            return false;
        for (qsizetype i = 0; i < a.size(); ++i) {
            if (a.at(i).paneId != b.at(i).paneId || a.at(i).name != b.at(i).name
                || a.at(i).worktree != b.at(i).worktree || a.at(i).baseRef != b.at(i).baseRef)
                return false;
        }
        return true;
    };
    if (sameTargets(d->targets, targets))
        return;

    const ReviewTarget* previous = d->currentTarget();
    const ReviewTarget before = previous ? *previous : ReviewTarget{};
    d->targets = targets;
    d->rebuildTargetButtons();
    if (const ReviewTarget* next = d->currentTarget()) {
        if (next->worktree != before.worktree || next->baseRef != before.baseRef)
            d->openTarget(d->currentPane, true);
    } else if (!targets.isEmpty()) {
        d->openTarget(targets.first().paneId, false);
    } else {
        d->clear();
    }
}

void GitToolView::showTarget(const QString& paneId)
{
    d->openTarget(paneId, false);
}

QString GitToolView::currentPaneId() const
{
    return d->currentPane;
}

QString GitToolView::currentFile() const
{
    return d->currentFile;
}

int GitToolView::fileCount() const
{
    return d->loading ? 0 : d->tree->topLevelItemCount();
}

int GitToolView::reviewedCount() const
{
    return d->reviewed.value(d->currentPane).size();
}

void GitToolView::refresh()
{
    if (!d->currentPane.isEmpty())
        d->openTarget(d->currentPane, true);
}

void GitToolView::setPendingCommentCount(int count)
{
    d->pendingLabel->setText(QStringLiteral("Comentários pendentes: %1").arg(count));
    d->sendButton->setText(QStringLiteral("Enviar revisão (%1)").arg(count));
    d->sendButton->setEnabled(count > 0);
}

}
