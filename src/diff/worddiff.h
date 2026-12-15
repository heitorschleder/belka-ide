#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace belka::diff {

struct Range {
    int start = 0;
    int length = 0;
    bool operator==(const Range&) const = default;
};

struct WordDiff {
    QList<Range> oldRanges;
    QList<Range> newRanges;
};

WordDiff wordDiff(const QString& oldLine, const QString& newLine);

struct LineRange {
    int line = 0;
    int start = 0;
    int length = 0;
    bool operator==(const LineRange&) const = default;
};

struct ChunkWordDiff {
    QList<LineRange> oldRanges;
    QList<LineRange> newRanges;
};

ChunkWordDiff chunkWordDiff(const QStringList& oldLines, const QStringList& newLines);

}
