#include "git/documentbuilder.h"

#include <algorithm>

namespace belka::git {

namespace {

QStringList splitLines(const QString& text)
{
    if (text.isEmpty())
        return {};
    QStringList lines = text.split(u'\n');
    if (text.endsWith(u'\n'))
        lines.removeLast();
    return lines;
}

void appendChunks(QList<diff::Chunk>& chunks, const Hunk& hunk)
{
    int oldPos = std::max(0, hunk.oldCount == 0 ? hunk.oldStart : hunk.oldStart - 1);
    int newPos = std::max(0, hunk.newCount == 0 ? hunk.newStart : hunk.newStart - 1);

    diff::Chunk chunk;
    bool open = false;
    const auto flush = [&] {
        if (!open)
            return;
        if (chunk.leftCount > 0 && chunk.rightCount > 0)
            chunk.kind = diff::ChunkKind::Modified;
        else if (chunk.rightCount > 0)
            chunk.kind = diff::ChunkKind::Added;
        else
            chunk.kind = diff::ChunkKind::Removed;
        chunks.append(chunk);
        open = false;
    };

    for (const DiffLine& line : hunk.lines) {
        if (line.kind == LineKind::Context) {
            flush();
            ++oldPos;
            ++newPos;
            continue;
        }
        if (!open) {
            chunk = diff::Chunk{};
            chunk.leftStart = oldPos;
            chunk.rightStart = newPos;
            open = true;
        }
        if (line.kind == LineKind::Removed) {
            ++chunk.leftCount;
            ++oldPos;
        } else {
            ++chunk.rightCount;
            ++newPos;
        }
    }
    flush();
}

}

diff::DiffDocument toDocument(const FileDiff& fileDiff)
{
    diff::DiffDocument document;
    document.leftTitle = fileDiff.change.oldPath.isEmpty() ? fileDiff.change.path : fileDiff.change.oldPath;
    document.rightTitle = fileDiff.change.path;
    document.leftLines = splitLines(fileDiff.oldText);
    document.rightLines = splitLines(fileDiff.newText);
    for (const Hunk& hunk : fileDiff.hunks)
        appendChunks(document.chunks, hunk);
    return document;
}

}
