#include "diff/sidebysidediffview.h"

#include "diff/codehighlighter.h"
#include "diff/worddiff.h"

#include <QAbstractScrollArea>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QWheelEvent>

#include <functional>

namespace belka::diff {

namespace {

const QColor kEditorBg("#1E1F22");
const QColor kEditorText("#BCBEC4");
const QColor kGutterText("#7F8691");
const QColor kModifiedLine("#233A52");
const QColor kModifiedWord("#2F5585");
const QColor kAddedLine("#294436");
const QColor kRemovedLine("#3C3E42");
const QColor kAccent("#3574F0");

constexpr int kConnectorWidth = 48;
constexpr int kNumberPadding = 16;
constexpr int kCommentBandWidth = 18;
constexpr int kLeftTextMargin = 8;
constexpr int kTextLeftMargin = 8;

QColor chunkColor(ChunkKind kind)
{
    switch (kind) {
    case ChunkKind::Modified:
        return kModifiedLine;
    case ChunkKind::Added:
        return kAddedLine;
    case ChunkKind::Removed:
        return kRemovedLine;
    }
    return kModifiedLine;
}

QFont editorFont()
{
    if (QFontDatabase::families().contains(QStringLiteral("JetBrains Mono"))) {
        QFont font(QStringLiteral("JetBrains Mono"), 10);
        font.setStyleHint(QFont::Monospace);
        return font;
    }
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSize(10);
    return font;
}

QString paddedText(QStringList lines, int rows)
{
    while (lines.size() < rows) {
        lines.append(QString());
    }
    return lines.join(QLatin1Char('\n'));
}

QTextEdit::ExtraSelection lineSelection(const QTextBlock& block, const QColor& color)
{
    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(color);
    selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    selection.cursor = QTextCursor(block);
    selection.cursor.clearSelection();
    return selection;
}

QTextEdit::ExtraSelection wordSelection(const QTextBlock& block, const Range& range)
{
    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(kModifiedWord);
    const int textLength = block.length() - 1;
    const int start = qBound(0, range.start, textLength);
    const int end = qBound(start, range.start + range.length, textLength);
    selection.cursor = QTextCursor(block);
    selection.cursor.setPosition(block.position() + start);
    selection.cursor.setPosition(block.position() + end, QTextCursor::KeepAnchor);
    return selection;
}

class DiffEditor : public QPlainTextEdit {
public:
    explicit DiffEditor(QWidget* parent) : QPlainTextEdit(parent)
    {
        setReadOnly(true);
        setLineWrapMode(NoWrap);
        setFrameShape(NoFrame);
        setFont(editorFont());
        QPalette pal = palette();
        pal.setColor(QPalette::Base, kEditorBg);
        pal.setColor(QPalette::Text, kEditorText);
        setPalette(pal);
    }

    void setWheelRedirect(QAbstractScrollArea* target) { wheelRedirect = target; }

    void setTextRightMargin(int pixels) { setViewportMargins(0, 0, pixels, 0); }

    int lineTop(int line) const
    {
        const QTextBlock block = document()->findBlockByNumber(line);
        if (block.isValid()) {
            return qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
        }
        const QTextBlock last = document()->findBlockByNumber(document()->blockCount() - 1);
        return qRound(blockBoundingGeometry(last).translated(contentOffset()).bottom());
    }

    int lineHeight() const { return fontMetrics().lineSpacing(); }

    int firstVisibleLine() const { return firstVisibleBlock().blockNumber(); }

    int lineAtY(int y) const { return cursorForPosition(QPoint(0, y)).blockNumber(); }

protected:
    void wheelEvent(QWheelEvent* event) override
    {
        if (wheelRedirect) {
            QCoreApplication::sendEvent(wheelRedirect->viewport(), event);
            return;
        }
        QPlainTextEdit::wheelEvent(event);
    }

private:
    QAbstractScrollArea* wheelRedirect = nullptr;
};

class LineGutter : public QWidget {
public:
    LineGutter(DiffEditor* editor, bool withCommentBand, QWidget* parent)
        : QWidget(parent), editor(editor), commentBand(withCommentBand ? kCommentBandWidth : 0)
    {
        setFont(editor->font());
        setMouseTracking(withCommentBand);
    }

    std::function<void(int)> onAddComment;

    void setLineCount(int count)
    {
        lineCount = count;
        const int digits = QString::number(qMax(1, count)).size();
        const int numbersWidth = digits * QFontMetrics(font()).horizontalAdvance(QLatin1Char('0')) + kNumberPadding;
        setFixedWidth(numbersWidth + commentBand);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), kEditorBg);
        painter.setFont(font());
        painter.setPen(kGutterText);
        const int lh = editor->lineHeight();
        const int textRight = width() - commentBand - 8;
        for (int line = editor->firstVisibleLine(); line < lineCount; ++line) {
            const int top = editor->lineTop(line);
            if (top > height()) {
                break;
            }
            if (top + lh < 0) {
                continue;
            }
            painter.drawText(QRect(0, top, textRight, lh), Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(line + 1));
        }
        if (commentBand > 0 && hoveredLine >= 0 && hoveredLine < lineCount) {
            const qreal top = editor->lineTop(hoveredLine);
            const QRectF button(width() - commentBand / 2.0 - 7, top + lh / 2.0 - 7, 14, 14);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(kAccent);
            painter.drawRoundedRect(button, 3, 3);
            painter.setPen(Qt::white);
            painter.drawText(button, Qt::AlignCenter, QStringLiteral("+"));
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        const int line = lineUnder(event->position().toPoint());
        if (line != hoveredLine) {
            hoveredLine = line;
            update();
        }
    }

    void leaveEvent(QEvent*) override
    {
        hoveredLine = -1;
        update();
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        const int line = lineUnder(event->position().toPoint());
        if (line >= 0 && onAddComment) {
            onAddComment(line);
        }
    }

private:
    int lineUnder(const QPoint& point) const
    {
        if (commentBand == 0 || point.x() < width() - commentBand || lineCount == 0) {
            return -1;
        }
        const int line = editor->lineAtY(point.y());
        if (line >= lineCount || point.y() >= editor->lineTop(lineCount)) {
            return -1;
        }
        return line;
    }

    DiffEditor* editor;
    int commentBand;
    int lineCount = 0;
    int hoveredLine = -1;
};

class ConnectorStrip : public QWidget {
public:
    ConnectorStrip(const DiffEditor* left, const DiffEditor* right, QWidget* parent)
        : QWidget(parent), left(left), right(right)
    {
        setFixedWidth(kConnectorWidth);
    }

    const DiffDocument* document = nullptr;
    int currentChunk = -1;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), kEditorBg);
        if (!document) {
            return;
        }
        for (int i = 0; i < document->chunks.size(); ++i) {
            if (i != currentChunk) {
                paintChunk(painter, document->chunks.at(i), false);
            }
        }
        if (currentChunk >= 0 && currentChunk < document->chunks.size()) {
            paintChunk(painter, document->chunks.at(currentChunk), true);
        }
    }

private:
    void paintChunk(QPainter& painter, const Chunk& chunk, bool current) const
    {
        const qreal w = width();
        const qreal lt = left->lineTop(chunk.leftStart);
        const qreal lb = left->lineTop(chunk.leftStart + chunk.leftCount);
        const qreal rt = right->lineTop(chunk.rightStart);
        const qreal rb = right->lineTop(chunk.rightStart + chunk.rightCount);

        QPainterPath path;
        path.moveTo(0, lt);
        path.cubicTo(w / 2, lt, w / 2, rt, w, rt);
        path.lineTo(w, rb);
        path.cubicTo(w / 2, rb, w / 2, lb, 0, lb);
        path.closeSubpath();

        painter.setPen(current ? QPen(kAccent, 1) : Qt::NoPen);
        painter.setBrush(chunkColor(chunk.kind));
        painter.drawPath(path);
    }

    const DiffEditor* left;
    const DiffEditor* right;
};

}

struct SideBySideDiffView::Private {
    DiffDocument document;
    int currentChunk = -1;
    DiffEditor* leftEditor = nullptr;
    DiffEditor* rightEditor = nullptr;
    LineGutter* leftGutter = nullptr;
    LineGutter* rightGutter = nullptr;
    ConnectorStrip* strip = nullptr;
    CodeHighlighter* leftHighlighter = nullptr;
    CodeHighlighter* rightHighlighter = nullptr;
    bool leftShown = true;
    bool rightShown = true;

    int mapRightToLeft(int rightValue) const;
    void applyHighlights();
    void refresh();
};

void SideBySideDiffView::Private::applyHighlights()
{
    QList<QTextEdit::ExtraSelection> leftSelections;
    QList<QTextEdit::ExtraSelection> rightSelections;

    for (const Chunk& chunk : document.chunks) {
        for (int i = 0; i < chunk.leftCount; ++i) {
            leftSelections.append(lineSelection(leftEditor->document()->findBlockByNumber(chunk.leftStart + i), chunkColor(chunk.kind)));
        }
        for (int i = 0; i < chunk.rightCount; ++i) {
            rightSelections.append(lineSelection(rightEditor->document()->findBlockByNumber(chunk.rightStart + i), chunkColor(chunk.kind)));
        }
        if (chunk.kind != ChunkKind::Modified) {
            continue;
        }
        const ChunkWordDiff words = chunkWordDiff(document.leftLines.mid(chunk.leftStart, chunk.leftCount),
                                                  document.rightLines.mid(chunk.rightStart, chunk.rightCount));
        for (const LineRange& range : words.oldRanges) {
            const QTextBlock block = leftEditor->document()->findBlockByNumber(chunk.leftStart + range.line);
            leftSelections.append(wordSelection(block, Range{range.start, range.length}));
        }
        for (const LineRange& range : words.newRanges) {
            const QTextBlock block = rightEditor->document()->findBlockByNumber(chunk.rightStart + range.line);
            rightSelections.append(wordSelection(block, Range{range.start, range.length}));
        }
    }

    leftEditor->setExtraSelections(leftSelections);
    rightEditor->setExtraSelections(rightSelections);
}

void SideBySideDiffView::Private::refresh()
{
    leftShown = !document.leftLines.isEmpty() || document.rightLines.isEmpty();
    rightShown = !document.rightLines.isEmpty() || document.leftLines.isEmpty();

    const int rows = qMax(document.leftLines.size(), document.rightLines.size());
    leftEditor->setPlainText(paddedText(document.leftLines, rows));
    rightEditor->setPlainText(paddedText(document.rightLines, rows));
    for (DiffEditor* editor : {leftEditor, rightEditor}) {
        QTextCursor cursor(editor->document());
        cursor.select(QTextCursor::Document);
        QTextBlockFormat format;
        format.setLeftMargin(kTextLeftMargin);
        cursor.mergeBlockFormat(format);
    }
    const Language language = languageForFile(document.rightTitle);
    delete leftHighlighter;
    delete rightHighlighter;
    leftHighlighter = new CodeHighlighter(leftEditor->document(), language);
    rightHighlighter = new CodeHighlighter(rightEditor->document(), language);
    leftGutter->setLineCount(document.leftLines.size());
    rightGutter->setLineCount(document.rightLines.size());
    applyHighlights();
    strip->document = &document;
    strip->currentChunk = currentChunk;

    leftEditor->setVisible(leftShown);
    leftGutter->setVisible(leftShown);
    strip->setVisible(leftShown && rightShown);
    rightEditor->setVisible(rightShown);
    rightGutter->setVisible(rightShown);
    leftEditor->setWheelRedirect(rightShown ? rightEditor : nullptr);
    leftEditor->setVerticalScrollBarPolicy(rightShown ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);

    leftEditor->verticalScrollBar()->setValue(0);
    rightEditor->verticalScrollBar()->setValue(0);
    strip->update();
}

int SideBySideDiffView::Private::mapRightToLeft(int rightValue) const
{
    struct Anchor {
        int right;
        int left;
    };
    QList<Anchor> anchors;
    anchors.append({0, 0});
    for (const Chunk& chunk : document.chunks) {
        anchors.append({chunk.rightStart, chunk.leftStart});
        anchors.append({chunk.rightStart + chunk.rightCount, chunk.leftStart + chunk.leftCount});
    }
    anchors.append({static_cast<int>(document.rightLines.size()), static_cast<int>(document.leftLines.size())});

    for (qsizetype i = 0; i + 1 < anchors.size(); ++i) {
        const Anchor& a = anchors.at(i);
        const Anchor& b = anchors.at(i + 1);
        if (rightValue < a.right || rightValue > b.right) {
            continue;
        }
        if (b.right == a.right) {
            return b.left;
        }
        const double t = static_cast<double>(rightValue - a.right) / (b.right - a.right);
        return qRound(a.left + t * (b.left - a.left));
    }
    return rightValue <= 0 ? 0 : static_cast<int>(document.leftLines.size());
}

SideBySideDiffView::SideBySideDiffView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    d->leftEditor = new DiffEditor(this);
    d->rightEditor = new DiffEditor(this);
    d->leftEditor->setObjectName(QStringLiteral("leftEditor"));
    d->rightEditor->setObjectName(QStringLiteral("rightEditor"));
    d->leftEditor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    d->leftEditor->setTextRightMargin(kLeftTextMargin);
    d->leftEditor->setWheelRedirect(d->rightEditor);
    d->leftGutter = new LineGutter(d->leftEditor, false, this);
    d->rightGutter = new LineGutter(d->rightEditor, true, this);
    d->strip = new ConnectorStrip(d->leftEditor, d->rightEditor, this);
    d->leftGutter->setObjectName(QStringLiteral("leftGutter"));
    d->rightGutter->setObjectName(QStringLiteral("rightGutter"));
    d->strip->setObjectName(QStringLiteral("connectorStrip"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->leftEditor, 1);
    layout->addWidget(d->leftGutter);
    layout->addWidget(d->strip);
    layout->addWidget(d->rightGutter);
    layout->addWidget(d->rightEditor, 1);

    d->rightGutter->onAddComment = [this](int line) { emit addCommentRequested(line); };

    connect(d->leftEditor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        d->leftGutter->update();
        d->rightGutter->update();
        d->strip->update();
    });
    connect(d->rightEditor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        d->leftEditor->verticalScrollBar()->setValue(d->mapRightToLeft(value));
        d->leftGutter->update();
        d->rightGutter->update();
        d->strip->update();
    });
}

SideBySideDiffView::~SideBySideDiffView() = default;

void SideBySideDiffView::setDocument(const DiffDocument& document)
{
    d->document = document;
    d->currentChunk = document.chunks.isEmpty() ? -1 : 0;
    d->refresh();
    emit currentChunkChanged(d->currentChunk, static_cast<int>(d->document.chunks.size()));
}

const DiffDocument& SideBySideDiffView::document() const { return d->document; }

int SideBySideDiffView::chunkCount() const { return static_cast<int>(d->document.chunks.size()); }

int SideBySideDiffView::currentChunk() const { return d->currentChunk; }

void SideBySideDiffView::goToChunk(int index)
{
    if (index < 0 || index >= chunkCount()) {
        return;
    }
    d->currentChunk = index;
    d->strip->currentChunk = index;
    const Chunk& chunk = d->document.chunks.at(index);
    DiffEditor* scroller = d->rightShown ? d->rightEditor : d->leftEditor;
    const int line = d->rightShown ? chunk.rightStart : chunk.leftStart;
    const int visibleLines = qMax(1, scroller->viewport()->height() / scroller->lineHeight());
    scroller->verticalScrollBar()->setValue(qMax(0, line - visibleLines / 3));
    d->strip->update();
    emit currentChunkChanged(index, chunkCount());
}

void SideBySideDiffView::nextChunk() { goToChunk(d->currentChunk + 1); }

void SideBySideDiffView::previousChunk() { goToChunk(d->currentChunk - 1); }

}
