#include "diff/chunkminimap.h"

#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>

#include <algorithm>

namespace belka::diff {

namespace {

const QColor kBackground("#26282C");
const QColor kModifiedMark("#3574F0");
const QColor kAddedMark("#5A9E6F");
const QColor kRemovedMark("#8A919C");
const QColor kVisibleFill(255, 255, 255, 58);
const QColor kVisibleEdge(255, 255, 255, 110);

constexpr int kMinimapWidth = 10;
constexpr int kMarkInset = 1;
constexpr int kMinMarkHeight = 3;
constexpr int kMinVisibleHeight = 6;

QColor markColor(ChunkKind kind)
{
    switch (kind) {
    case ChunkKind::Modified:
        return kModifiedMark;
    case ChunkKind::Added:
        return kAddedMark;
    case ChunkKind::Removed:
        return kRemovedMark;
    }
    return kModifiedMark;
}

}

ChunkMinimap::ChunkMinimap(QWidget* parent) : QWidget(parent)
{
    setFixedWidth(kMinimapWidth);
}

void ChunkMinimap::setTotalLines(int lines)
{
    total = lines;
    rebuildMarkRects();
    update();
}

void ChunkMinimap::setMarks(QList<MinimapMark> marks)
{
    markList = std::move(marks);
    rebuildMarkRects();
    update();
}

void ChunkMinimap::setVisibleLines(double first, double last)
{
    visibleFirst = first;
    visibleLast = last;
    update();
}

int ChunkMinimap::totalLines() const
{
    return total;
}

const QList<MinimapMark>& ChunkMinimap::marks() const
{
    return markList;
}

const QList<QRect>& ChunkMinimap::markRects() const
{
    return rects;
}

QRect ChunkMinimap::visibleRect() const
{
    if (total <= 0) {
        return {};
    }
    const int top = yOfLine(visibleFirst);
    const int bottom = yOfLine(visibleLast + 1);
    const int height = std::max(kMinVisibleHeight, bottom - top);
    return QRect(0, std::min(top, this->height() - height), width(), height);
}

void ChunkMinimap::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), kBackground);
    for (int i = 0; i < rects.size(); ++i) {
        painter.fillRect(rects.at(i), markColor(markList.at(i).kind));
    }
    painter.fillRect(visibleRect(), kVisibleFill);
    painter.setPen(kVisibleEdge);
    painter.drawRect(visibleRect().adjusted(0, 0, -1, -1));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::white, 1));
    for (int i = 0; i < rects.size(); ++i) {
        if (markList.at(i).current) {
            painter.drawRect(rects.at(i).adjusted(0, 0, -1, -1));
        }
    }
}

void ChunkMinimap::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    rebuildMarkRects();
}

void ChunkMinimap::mousePressEvent(QMouseEvent* event)
{
    requestLineAt(event->position().toPoint().y());
}

void ChunkMinimap::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() & Qt::LeftButton) {
        requestLineAt(event->position().toPoint().y());
    }
}

void ChunkMinimap::rebuildMarkRects()
{
    rects.clear();
    if (total <= 0 || height() <= 0) {
        return;
    }
    for (const MinimapMark& mark : markList) {
        const int top = yOfLine(mark.first);
        const int bottom = yOfLine(mark.first + mark.count);
        const int markHeight = std::max(kMinMarkHeight, bottom - top);
        const int y = std::min(top, height() - markHeight);
        rects.append(QRect(kMarkInset, y, width() - 2 * kMarkInset, markHeight));
    }
}

double ChunkMinimap::lineAtY(int y) const
{
    if (height() <= 0) {
        return 0;
    }
    return std::clamp(static_cast<double>(y) * total / height(), 0.0, static_cast<double>(total));
}

int ChunkMinimap::yOfLine(double line) const
{
    return qRound(line * height() / total);
}

void ChunkMinimap::requestLineAt(int y)
{
    if (total > 0) {
        emit lineRequested(lineAtY(y));
    }
}

}
