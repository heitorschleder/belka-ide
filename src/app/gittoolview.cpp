#include "gittoolview.h"

#include "diff/sidebysidediffview.h"
#include "diff/unifieddiffview.h"
#include "git/documentbuilder.h"
#include "git/repository.h"
#include "icons.h"
#include "theme.h"

#include <QAction>
#include <QActionGroup>
#include <QButtonGroup>
#include <QCursor>
#include <QEnterEvent>
#include <QFontMetrics>

#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QSvgRenderer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <algorithm>
#include <vector>

namespace belka::app {

namespace {

constexpr int kSideView = 0;
constexpr int kUnifiedView = 1;
constexpr int kMessageView = 2;
constexpr int kNameColumn = 0;
constexpr int kPathRole = Qt::UserRole;
constexpr int kKindRole = Qt::UserRole + 1;
constexpr int kAddedRole = Qt::UserRole + 2;
constexpr int kRemovedRole = Qt::UserRole + 3;
constexpr int kFolderRole = Qt::UserRole + 4;
constexpr int kCountRole = Qt::UserRole + 5;
constexpr int kDirRole = Qt::UserRole + 6;
constexpr int kRowHeight = 26;
constexpr int kChevronSize = 12;
constexpr int kFolderSize = 14;
constexpr char kFileViewKey[] = "git/fileView";
constexpr char kFolderSvg[] = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/></svg>)";
constexpr char kTreeSvg[] = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4 5h6M8 12h8M8 19h8M6 5v14M6 12h2M6 19h2"/></svg>)";
constexpr char kListSvg[] = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01"/></svg>)";
constexpr int kPanelMinWidth = 220;
constexpr int kPanelMaxWidth = 600;
constexpr int kPanelDefaultWidth = 300;
constexpr int kSplitterHandleWidth = 5;
constexpr char kPanelWidthKey[] = "git/panelWidth";

QSettings panelSettings()
{
    return QSettings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
}

const QColor kAddedColor{0x73, 0xBD, 0x79};
const QColor kRemovedColor{0xE0, 0x6C, 0x75};
const QColor kIconColor{0xC9, 0xCB, 0xD1};
const QColor kIconDisabledColor{0x5A, 0x5D, 0x63};
const QColor kBranchIconColor{0x9D, 0xA0, 0xA8};
const QColor kSplitterLine{0x1A, 0x1B, 0x1E};
const QColor kCheckBorder{0x5A, 0x5D, 0x63};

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
        QWidget#gitBarSeparator { background: #393B40; }
        QLabel { color: %3; }
        QLabel[dim="true"] { color: %4; }
        QLabel#gitTab { background: %1; color: %3; border-bottom: 2px solid %6; padding: 0 12px; }
        QToolButton#agentSelector { background: transparent; border: 1px solid #43454A; border-radius: 4px; }
        QToolButton#agentSelector:hover { background: #393B40; }
        QToolButton#agentSelector:disabled { border-color: #393B40; }
        QToolButton#agentSelector::menu-indicator { image: none; width: 0px; }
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
        QPushButton[viewButton="true"] { background: transparent; border: none; border-radius: 4px; padding: 0; }
        QPushButton[viewButton="true"]:hover { background: #393B40; }
        QPushButton[viewButton="true"]:checked { background: #43454A; }
    )")
        .arg(hex(theme::editorBackground), hex(theme::panelBackground), hex(theme::text), hex(theme::textDim),
             hex(theme::tabActive), hex(theme::accent));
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

QWidget* makeVerticalSeparator(QWidget* parent)
{
    auto* line = new QWidget(parent);
    line->setObjectName(QStringLiteral("gitBarSeparator"));
    line->setAttribute(Qt::WA_StyledBackground);
    line->setFixedSize(1, 16);
    return line;
}

QPixmap svgPixmap(const char* markup, const QColor& color, int size)
{
    static QHash<QString, QPixmap> cache;
    const QString key = QString::fromLatin1(markup) + hex(color) + QString::number(size);
    if (cache.contains(key))
        return cache.value(key);
    QByteArray svg(markup);
    svg.replace("currentColor", hex(color).toLatin1());
    QSvgRenderer renderer(svg);
    QPixmap pixmap(size * 2, size * 2);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(2);
    QPainter painter(&pixmap);
    renderer.render(&painter, QRectF(0, 0, size, size));
    painter.end();
    cache.insert(key, pixmap);
    return pixmap;
}

QPushButton* makeViewButton(const QString& name, const char* svg, const QString& tooltip)
{
    auto* button = makeButton(QString(), name, true);
    button->setProperty("viewButton", true);
    button->setIcon(QIcon(svgPixmap(svg, kIconColor, 16)));
    button->setIconSize(QSize(16, 16));
    button->setFixedSize(24, 24);
    button->setToolTip(tooltip);
    return button;
}

constexpr int kMaxSideLines = 5000;
constexpr int kCheckSize = 14;
constexpr int kRowPadding = 8;
constexpr int kSideGap = 6;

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

QString directoryOf(const QString& path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? QString() : path.left(slash);
}

QString fileNameOf(const QString& path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? path : path.mid(slash + 1);
}

bool isFolder(const QTreeWidgetItem* item)
{
    return item->data(kNameColumn, kFolderRole).toBool();
}

int indexIn(const QList<QTreeWidgetItem*>& items, const QString& path)
{
    for (int i = 0; i < items.size(); ++i)
        if (items.at(i)->data(kNameColumn, kPathRole).toString() == path)
            return i;
    return -1;
}

void collectFiles(const QTreeWidgetItem* parent, QList<QTreeWidgetItem*>& out)
{
    for (int i = 0; i < parent->childCount(); ++i) {
        QTreeWidgetItem* child = parent->child(i);
        if (isFolder(child))
            collectFiles(child, out);
        else if (!child->data(kNameColumn, kPathRole).toString().isEmpty())
            out.append(child);
    }
}

struct DirNode {
    QString name;
    QString key;
    std::vector<DirNode> folders;
    std::vector<const git::FileChange*> files;
};

DirNode& childDir(DirNode& parent, const QString& name)
{
    for (DirNode& folder : parent.folders)
        if (folder.name == name)
            return folder;
    const QString key = parent.key.isEmpty() ? name : parent.key + QLatin1Char('/') + name;
    parent.folders.push_back(DirNode{name, key, {}, {}});
    return parent.folders.back();
}

void sortDirs(DirNode& dir)
{
    std::sort(dir.folders.begin(), dir.folders.end(), [](const DirNode& a, const DirNode& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    std::sort(dir.files.begin(), dir.files.end(), [](const git::FileChange* a, const git::FileChange* b) {
        return fileNameOf(a->path).compare(fileNameOf(b->path), Qt::CaseInsensitive) < 0;
    });
    for (DirNode& folder : dir.folders)
        sortDirs(folder);
}

DirNode buildDirTree(const QList<git::FileChange>& changes)
{
    DirNode root;
    for (const auto& change : changes) {
        DirNode* node = &root;
        const QStringList parts = change.path.split(QLatin1Char('/'));
        for (qsizetype i = 0; i + 1 < parts.size(); ++i)
            node = &childDir(*node, parts.at(i));
        node->files.push_back(&change);
    }
    sortDirs(root);
    return root;
}

int countFiles(const DirNode& dir)
{
    int count = static_cast<int>(dir.files.size());
    for (const DirNode& folder : dir.folders)
        count += countFiles(folder);
    return count;
}

QTreeWidgetItem* addFileItem(QTreeWidgetItem* parent, const git::FileChange& change, const QSet<QString>& reviewed,
                             bool showDir)
{
    auto* item = new QTreeWidgetItem(parent);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    item->setText(kNameColumn, change.path);
    item->setData(kNameColumn, kPathRole, change.path);
    item->setData(kNameColumn, kKindRole, static_cast<int>(change.kind));
    item->setData(kNameColumn, kAddedRole, change.additions);
    item->setData(kNameColumn, kRemovedRole, change.deletions);
    item->setData(kNameColumn, kDirRole, showDir ? directoryOf(change.path) : QString());
    item->setToolTip(kNameColumn, change.path);
    item->setCheckState(kNameColumn, reviewed.contains(change.path) ? Qt::Checked : Qt::Unchecked);
    item->setSizeHint(kNameColumn, QSize(0, kRowHeight));
    return item;
}

void addChildren(QTreeWidgetItem* parent, const DirNode& dir, const QSet<QString>& reviewed);

void addDirectory(QTreeWidgetItem* parent, const DirNode& dir, const QSet<QString>& reviewed)
{
    const DirNode* node = &dir;
    QString name = dir.name;
    while (node->files.empty() && node->folders.size() == 1) {
        node = &node->folders.front();
        name += QLatin1Char('/') + node->name;
    }
    auto* item = new QTreeWidgetItem(parent);
    item->setFlags(Qt::ItemIsEnabled);
    item->setText(kNameColumn, name);
    item->setData(kNameColumn, kFolderRole, true);
    item->setData(kNameColumn, kPathRole, node->key);
    item->setData(kNameColumn, kCountRole, countFiles(*node));
    item->setSizeHint(kNameColumn, QSize(0, kRowHeight));
    addChildren(item, *node, reviewed);
    item->setExpanded(true);
}

void addChildren(QTreeWidgetItem* parent, const DirNode& dir, const QSet<QString>& reviewed)
{
    for (const DirNode& folder : dir.folders)
        addDirectory(parent, folder, reviewed);
    for (const git::FileChange* change : dir.files)
        addFileItem(parent, *change, reviewed, false);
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

class FileRowDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QRect row = option.rect;
        painter->save();
        if (option.state & QStyle::State_Selected)
            painter->fillRect(QRect(0, row.top(), row.right() + 1, row.height()), theme::sidebarSelection);
        if (index.data(kFolderRole).toBool()) {
            paintFolder(painter, option, index);
            painter->restore();
            return;
        }

        paintCheckBox(painter, checkRect(row), static_cast<Qt::CheckState>(index.data(Qt::CheckStateRole).toInt()));

        const auto kind = static_cast<git::ChangeKind>(index.data(kKindRole).toInt());
        const QString path = index.data(kPathRole).toString();
        const int slash = path.lastIndexOf(QLatin1Char('/'));
        const QString name = slash < 0 ? path : path.mid(slash + 1);
        const QString dir = index.data(kDirRole).toString();

        QFont nameFont = option.font;
        QFont dirFont = option.font;
        if (dirFont.pointSizeF() > 0)
            dirFont.setPointSizeF(dirFont.pointSizeF() * 0.9);
        QColor nameColor = theme::text;
        if (kind == git::ChangeKind::Added || kind == git::ChangeKind::Untracked) {
            nameColor = kAddedColor;
        } else if (kind == git::ChangeKind::Deleted) {
            nameFont.setStrikeOut(true);
            nameColor = theme::textDim;
        }

        const QFontMetrics statsMetrics(option.font);
        const QString added = QStringLiteral("+%1").arg(index.data(kAddedRole).toInt());
        const QString removed = QStringLiteral("−%1").arg(index.data(kRemovedRole).toInt());
        const int addedWidth = statsMetrics.horizontalAdvance(added);
        const int removedWidth = statsMetrics.horizontalAdvance(removed);
        const int statsLeft = row.right() - kRowPadding - (addedWidth + kSideGap + removedWidth);
        const int textLeft = checkRect(row).right() + kRowPadding;
        const int available = qMax(0, statsLeft - kRowPadding - textLeft);

        const QFontMetrics nameMetrics(nameFont);
        const QString shownName = nameMetrics.elidedText(name, Qt::ElideRight, available);
        const int nameWidth = nameMetrics.horizontalAdvance(shownName);
        painter->setFont(nameFont);
        painter->setPen(nameColor);
        painter->drawText(QRect(textLeft, row.top(), available, row.height()), Qt::AlignVCenter | Qt::AlignLeft,
                          shownName);

        const int dirAvailable = available - nameWidth - kRowPadding;
        if (!dir.isEmpty() && dirAvailable > kRowPadding * 4) {
            const int dirLeft = textLeft + nameWidth + kRowPadding;
            painter->setFont(dirFont);
            painter->setPen(theme::textDim);
            painter->drawText(QRect(dirLeft, row.top(), dirAvailable, row.height()), Qt::AlignVCenter | Qt::AlignLeft,
                              QFontMetrics(dirFont).elidedText(dir, Qt::ElideMiddle, dirAvailable));
        }

        painter->setFont(option.font);
        painter->setPen(kAddedColor);
        painter->drawText(QRect(statsLeft, row.top(), addedWidth, row.height()), Qt::AlignVCenter | Qt::AlignLeft, added);
        painter->setPen(kRemovedColor);
        painter->drawText(QRect(statsLeft + addedWidth + kSideGap, row.top(), removedWidth, row.height()),
                          Qt::AlignVCenter | Qt::AlignLeft, removed);
        painter->restore();
    }

    void paintFolder(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        const QRect row = option.rect;
        const int centerY = row.top() + row.height() / 2;
        const int chevronLeft = row.left() + kRowPadding;
        const QPixmap chevron = icons::icon(icons::Icon::ChevronDown, kIconColor, kChevronSize).pixmap(kChevronSize);
        painter->save();
        painter->translate(chevronLeft + kChevronSize / 2.0, centerY);
        if (!(option.state & QStyle::State_Open))
            painter->rotate(-90);
        painter->drawPixmap(QPointF(-kChevronSize / 2.0, -kChevronSize / 2.0), chevron);
        painter->restore();

        const int iconLeft = chevronLeft + kChevronSize + kSideGap;
        painter->drawPixmap(iconLeft, centerY - kFolderSize / 2, svgPixmap(kFolderSvg, kBranchIconColor, kFolderSize));

        painter->setFont(option.font);
        const QString count = QString::number(index.data(kCountRole).toInt());
        const int countWidth = QFontMetrics(option.font).horizontalAdvance(count);
        const int countLeft = row.right() - kRowPadding - countWidth;
        painter->setPen(theme::textDim);
        painter->drawText(QRect(countLeft, row.top(), countWidth, row.height()), Qt::AlignVCenter | Qt::AlignLeft, count);

        const int nameLeft = iconLeft + kFolderSize + kSideGap;
        const int nameWidth = qMax(0, countLeft - kSideGap * 2 - nameLeft);
        painter->setPen(theme::text);
        painter->drawText(QRect(nameLeft, row.top(), nameWidth, row.height()), Qt::AlignVCenter | Qt::AlignLeft,
                          QFontMetrics(option.font).elidedText(index.data(Qt::DisplayRole).toString(),
                                                               Qt::ElideMiddle, nameWidth));
    }

    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option,
                     const QModelIndex& index) override
    {
        if (event->type() != QEvent::MouseButtonRelease)
            return QStyledItemDelegate::editorEvent(event, model, option, index);
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (!checkRect(option.rect).contains(mouse->position().toPoint()))
            return false;
        const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        return model->setData(index, static_cast<int>(checked ? Qt::Unchecked : Qt::Checked), Qt::CheckStateRole);
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return QSize(0, kRowHeight);
    }

private:
    static QRect checkRect(const QRect& row)
    {
        return QRect(row.left() + kRowPadding, row.top() + (row.height() - kCheckSize) / 2, kCheckSize, kCheckSize);
    }

    static void paintCheckBox(QPainter* painter, const QRect& box, Qt::CheckState state)
    {
        painter->setRenderHint(QPainter::Antialiasing);
        if (state == Qt::Checked) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(theme::accent);
            painter->drawRoundedRect(box, 3, 3);
            const QPixmap mark = icons::icon(icons::Icon::Check, Qt::white, 10).pixmap(10);
            painter->drawPixmap(box.center() - QPoint(mark.width() / 2, mark.height() / 2), mark);
            return;
        }
        painter->setPen(QPen(kCheckBorder, 1));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
    }
};

class SplitterHandle : public QSplitterHandle {
public:
    SplitterHandle(Qt::Orientation orientation, QSplitter* parent) : QSplitterHandle(orientation, parent) {}

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const int x = width() / 2;
        painter.fillRect(QRect(x, 0, 1, height()), hovered ? theme::accent : kSplitterLine);
    }

    void enterEvent(QEnterEvent*) override
    {
        hovered = true;
        update();
    }

    void leaveEvent(QEvent*) override
    {
        hovered = false;
        update();
    }

private:
    bool hovered = false;
};

class Splitter : public QSplitter {
public:
    using QSplitter::QSplitter;

protected:
    QSplitterHandle* createHandle() override { return new SplitterHandle(orientation(), this); }
};

}

struct GitToolView::Private {
    explicit Private(GitToolView* owner) : q(owner) {}

    GitToolView* q;
    QList<ReviewTarget> targets;
    QHash<QString, QSet<QString>> reviewed;
    QString currentPane;
    QString currentFile;
    QString branch;
    QString shortBase;
    bool documentShown = false;
    bool loading = false;
    int targetGeneration = 0;
    int fileGeneration = 0;
    QList<git::FileChange> changes;
    bool treeMode = true;

    QToolButton* agentSelector = nullptr;
    ElidedLabel* agentName = nullptr;
    QLabel* agentCountLabel = nullptr;
    QMenu* agentMenu = nullptr;
    QActionGroup* agentGroup = nullptr;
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
    QPushButton* treeButton = nullptr;
    QPushButton* flatButton = nullptr;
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

    void rebuildAgentMenu()
    {
        agentMenu->clear();
        for (const auto& target : targets) {
            QAction* action = agentMenu->addAction(target.name);
            action->setCheckable(true);
            action->setData(target.paneId);
            agentGroup->addAction(action);
            QObject::connect(action, &QAction::triggered, q, [this, paneId = target.paneId] {
                if (paneId != currentPane)
                    openTarget(paneId, false);
            });
        }
        updateAgentSelector();
    }

    void updateAgentSelector()
    {
        const ReviewTarget* target = currentTarget();
        agentName->setFullText(target ? target->name : QString());
        agentSelector->setToolTip(target ? target->name : QString());
        agentSelector->setEnabled(!targets.isEmpty());
        agentCountLabel->setText(targets.size() == 1 ? QStringLiteral("1 agente")
                                                     : QStringLiteral("%1 agentes").arg(targets.size()));
        for (QAction* action : agentGroup->actions())
            action->setChecked(action->data().toString() == currentPane);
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
        updateAgentSelector();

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
        changes = result.changes;
        populateTree();
        currentFile.clear();
        if (!result.opened || !result.error.isEmpty())
            showMessage(result.error.isEmpty() ? QStringLiteral("Repositório indisponível") : result.error);
        else if (changes.isEmpty())
            showMessage(QStringLiteral("Nenhuma alteração"));
        else
            selectPathOrFirst(previousFile);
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
        changes.clear();
        populateTree();
        updateBranch();
        showMessage(QStringLiteral("Nenhuma alteração"));
        updateControls();
    }

    void populateTree()
    {
        const QSignalBlocker blocker(tree);
        tree->clear();
        const QSet<QString> files = reviewed.value(currentPane);
        QTreeWidgetItem* root = tree->invisibleRootItem();
        if (treeMode)
            addChildren(root, buildDirTree(changes), files);
        else
            for (const auto& change : changes)
                addFileItem(root, change, files, true);
    }

    QList<QTreeWidgetItem*> fileItems() const
    {
        QList<QTreeWidgetItem*> items;
        collectFiles(tree->invisibleRootItem(), items);
        return items;
    }

    QTreeWidgetItem* fileItem(const QString& path) const
    {
        for (QTreeWidgetItem* item : fileItems())
            if (item->data(kNameColumn, kPathRole).toString() == path)
                return item;
        return nullptr;
    }

    void revealItem(QTreeWidgetItem* item)
    {
        for (QTreeWidgetItem* parent = item->parent(); parent; parent = parent->parent())
            parent->setExpanded(true);
    }

    void selectItem(QTreeWidgetItem* item)
    {
        revealItem(item);
        {
            const QSignalBlocker blocker(tree);
            tree->setCurrentItem(item);
        }
        tree->scrollToItem(item);
        loadFile(item->data(kNameColumn, kPathRole).toString());
    }

    void selectPathOrFirst(const QString& path)
    {
        const QList<QTreeWidgetItem*> items = fileItems();
        if (!items.isEmpty())
            selectItem(items.at(std::max(0, indexIn(items, path))));
    }

    void stepFile(int step)
    {
        const QList<QTreeWidgetItem*> items = fileItems();
        const int row = indexIn(items, currentFile);
        const int target = row + step;
        if (row >= 0 && target >= 0 && target < items.size())
            selectItem(items.at(target));
    }

    void advanceToUnreviewed()
    {
        const QList<QTreeWidgetItem*> items = fileItems();
        const QSet<QString> files = reviewed.value(currentPane);
        for (int row = indexIn(items, currentFile) + 1; row < items.size(); ++row) {
            if (!files.contains(items.at(row)->data(kNameColumn, kPathRole).toString())) {
                selectItem(items.at(row));
                return;
            }
        }
    }

    void setTreeMode(bool useTree)
    {
        treeMode = useTree;
        panelSettings().setValue(QLatin1String(kFileViewKey), QLatin1String(useTree ? "tree" : "flat"));
        treeButton->setChecked(useTree);
        flatButton->setChecked(!useTree);
        if (loading)
            return;
        const QString keep = currentFile;
        populateTree();
        if (QTreeWidgetItem* item = fileItem(keep)) {
            revealItem(item);
            const QSignalBlocker blocker(tree);
            tree->setCurrentItem(item);
            tree->scrollToItem(item);
        }
        updateControls();
    }

    void toggleReviewed()
    {
        QTreeWidgetItem* item = fileItem(currentFile);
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
        const QList<QTreeWidgetItem*> items = fileItems();
        const int count = loading ? 0 : items.size();
        const int row = loading ? -1 : indexIn(items, currentFile);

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
    d->treeMode = panelSettings().value(QLatin1String(kFileViewKey), QStringLiteral("tree")).toString() != QLatin1String("flat");

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("gitSidebar"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setMinimumWidth(kPanelMinWidth);
    sidebar->setMaximumWidth(kPanelMaxWidth);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    auto* header = new QWidget(sidebar);
    auto* headerLayout = new QVBoxLayout(header);
    headerLayout->setContentsMargins(12, 10, 12, 10);
    headerLayout->setSpacing(8);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* title = makeLabel(QStringLiteral("Alterações"));
    QFont titleFont = theme::uiFont();
    titleFont.setBold(true);
    title->setFont(titleFont);
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    d->treeButton = makeViewButton(QStringLiteral("treeViewButton"), kTreeSvg, QStringLiteral("Árvore de pastas"));
    d->flatButton = makeViewButton(QStringLiteral("flatViewButton"), kListSvg, QStringLiteral("Lista de arquivos"));
    auto* viewGroup = new QButtonGroup(header);
    viewGroup->addButton(d->treeButton);
    viewGroup->addButton(d->flatButton);
    d->treeButton->setChecked(d->treeMode);
    d->flatButton->setChecked(!d->treeMode);
    titleRow->addWidget(d->treeButton);
    titleRow->addWidget(d->flatButton);
    d->agentCountLabel = makeLabel(QString(), true);
    titleRow->addWidget(d->agentCountLabel);
    headerLayout->addLayout(titleRow);

    d->agentMenu = new QMenu(header);
    d->agentGroup = new QActionGroup(d->agentMenu);
    d->agentGroup->setExclusive(true);
    d->agentSelector = new QToolButton(header);
    d->agentSelector->setObjectName(QStringLiteral("agentSelector"));
    d->agentSelector->setPopupMode(QToolButton::InstantPopup);
    d->agentSelector->setMenu(d->agentMenu);
    d->agentSelector->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    d->agentSelector->setFixedHeight(28);
    auto* selectorLayout = new QHBoxLayout(d->agentSelector);
    selectorLayout->setContentsMargins(8, 4, 8, 4);
    selectorLayout->setSpacing(6);
    d->agentName = new ElidedLabel(d->agentSelector);
    d->agentName->setAttribute(Qt::WA_TransparentForMouseEvents);
    selectorLayout->addWidget(d->agentName, 1);
    auto* chevron = makeLabel(QString());
    chevron->setAttribute(Qt::WA_TransparentForMouseEvents);
    chevron->setPixmap(icons::icon(icons::Icon::ChevronDown, kIconColor, 14).pixmap(14));
    selectorLayout->addWidget(chevron);
    headerLayout->addWidget(d->agentSelector);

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
    d->tree->setColumnCount(1);
    d->tree->setHeaderHidden(true);
    d->tree->setRootIsDecorated(false);
    d->tree->setExpandsOnDoubleClick(false);
    d->tree->setContextMenuPolicy(Qt::CustomContextMenu);
    d->tree->setSelectionMode(QAbstractItemView::SingleSelection);
    d->tree->setItemDelegate(new FileRowDelegate(d->tree));
    d->tree->header()->setStretchLastSection(true);
    d->tree->header()->setSectionResizeMode(kNameColumn, QHeaderView::Stretch);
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
    bar->addSpacing(12);
    bar->addWidget(makeVerticalSeparator(diffArea));
    bar->addSpacing(12);
    bar->addWidget(d->fileCountLabel);
    bar->addSpacing(12);
    bar->addWidget(d->chunkLabel);
    bar->addSpacing(12);
    bar->addWidget(makeVerticalSeparator(diffArea));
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

    auto* splitter = new Splitter(Qt::Horizontal, this);
    splitter->setHandleWidth(kSplitterHandleWidth);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(sidebar);
    splitter->addWidget(diffArea);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    const int panelWidth = panelSettings().value(QLatin1String(kPanelWidthKey), kPanelDefaultWidth).toInt();
    splitter->setSizes({qBound(kPanelMinWidth, panelWidth, kPanelMaxWidth), 1});
    layout->addWidget(splitter);
    connect(splitter, &QSplitter::splitterMoved, this, [sidebar] {
        panelSettings().setValue(QLatin1String(kPanelWidthKey), sidebar->width());
    });

    auto requestComment = [this](int line) {
        const QStringList& lines = d->sideView->document().rightLines;
        emit commentRequested(d->currentFile, line, line >= 0 && line < lines.size() ? lines.at(line) : QString(), QCursor::pos());
    };
    connect(d->sideView, &diff::SideBySideDiffView::addCommentRequested, this, requestComment);
    connect(d->unifiedView, &diff::UnifiedDiffView::addCommentRequested, this, requestComment);
    connect(d->sideView, &diff::SideBySideDiffView::currentChunkChanged, this, [this] { d->updateControls(); });
    connect(d->unifiedView, &diff::UnifiedDiffView::currentChunkChanged, this, [this] { d->updateControls(); });
    connect(d->tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current) {
        if (!current || isFolder(current))
            return;
        const QString path = current->data(kNameColumn, kPathRole).toString();
        if (!path.isEmpty())
            d->loadFile(path);
    });
    connect(d->tree, &QTreeWidget::itemClicked, this, [](QTreeWidgetItem* item, int) {
        if (isFolder(item))
            item->setExpanded(!item->isExpanded());
    });
    connect(d->tree, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (const QTreeWidgetItem* item = d->tree->itemAt(pos); !item || !isFolder(item))
            return;
        QMenu menu(d->tree);
        QTreeWidget* tree = d->tree;
        menu.addAction(QStringLiteral("Expandir tudo"), [tree] { tree->expandAll(); });
        menu.addAction(QStringLiteral("Recolher tudo"), [tree] { tree->collapseAll(); });
        menu.exec(d->tree->viewport()->mapToGlobal(pos));
    });
    connect(d->treeButton, &QPushButton::clicked, this, [this] { d->setTreeMode(true); });
    connect(d->flatButton, &QPushButton::clicked, this, [this] { d->setTreeMode(false); });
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
    d->rebuildAgentMenu();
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
    return d->loading ? 0 : static_cast<int>(d->fileItems().size());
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
