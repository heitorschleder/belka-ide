#pragma once

#include "diff/diffdocument.h"

#include <QList>
#include <QRect>
#include <QWidget>

namespace belka::diff {

struct MinimapMark {
    int first = 0;
    int count = 0;
    ChunkKind kind = ChunkKind::Modified;
    bool current = false;
};

class ChunkMinimap : public QWidget {
    Q_OBJECT

public:
    explicit ChunkMinimap(QWidget* parent = nullptr);

    void setTotalLines(int lines);
    void setMarks(QList<MinimapMark> marks);
    void setVisibleLines(double first, double last);

    int totalLines() const;
    const QList<MinimapMark>& marks() const;
    const QList<QRect>& markRects() const;
    QRect visibleRect() const;

signals:
    void lineRequested(double line);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    void rebuildMarkRects();
    double lineAtY(int y) const;
    int yOfLine(double line) const;
    void requestLineAt(int y);

    int total = 0;
    QList<MinimapMark> markList;
    QList<QRect> rects;
    double visibleFirst = 0;
    double visibleLast = 0;
};

}
