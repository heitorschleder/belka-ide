#pragma once

#include <QList>
#include <QString>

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

}
