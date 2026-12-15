#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace belka::diff {

enum class ChunkKind { Modified, Added, Removed };

// Line numbers are 0-based; a count of 0 marks the insertion point on that side.
struct Chunk {
    int leftStart = 0;
    int leftCount = 0;
    int rightStart = 0;
    int rightCount = 0;
    ChunkKind kind = ChunkKind::Modified;
};

struct DiffDocument {
    QString leftTitle;
    QString rightTitle;
    QStringList leftLines;
    QStringList rightLines;
    QList<Chunk> chunks;
};

}
