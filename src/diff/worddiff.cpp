#include "diff/worddiff.h"

#include <QStringView>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace belka::diff {

namespace {

constexpr qsizetype kMaxLcsCells = 250000;

struct Token {
    int start = 0;
    int length = 0;
    QStringView text;
    int line = 0;
};

struct Matches {
    std::vector<bool> oldMatched;
    std::vector<bool> newMatched;
};

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == u'_';
}

QList<Token> tokenize(const QString& line, int lineIndex = 0)
{
    QList<Token> tokens;
    const QStringView view(line);
    const int size = int(line.size());
    int start = 0;
    while (start < size) {
        const QChar first = line.at(start);
        int end = start + 1;
        if (isWordChar(first)) {
            while (end < size && isWordChar(line.at(end)))
                ++end;
        } else if (first.isSpace()) {
            while (end < size && line.at(end).isSpace())
                ++end;
        }
        tokens.append(Token{start, end - start, view.mid(start, end - start), lineIndex});
        start = end;
    }
    return tokens;
}

Matches longestCommonSubsequence(const QList<Token>& oldTokens, const QList<Token>& newTokens)
{
    const std::size_t n = std::size_t(oldTokens.size());
    const std::size_t m = std::size_t(newTokens.size());
    const std::size_t width = m + 1;
    std::vector<int> table((n + 1) * width, 0);
    const auto cell = [&](std::size_t i, std::size_t j) -> int& { return table[i * width + j]; };
    const auto same = [&](std::size_t i, std::size_t j) {
        return oldTokens[qsizetype(i)].text == newTokens[qsizetype(j)].text;
    };

    for (std::size_t i = n; i-- > 0;) {
        for (std::size_t j = m; j-- > 0;) {
            if (same(i, j))
                cell(i, j) = cell(i + 1, j + 1) + 1;
            else
                cell(i, j) = std::max(cell(i + 1, j), cell(i, j + 1));
        }
    }

    Matches matches{std::vector<bool>(n, false), std::vector<bool>(m, false)};
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < n && j < m) {
        if (same(i, j) && cell(i, j) == cell(i + 1, j + 1) + 1) {
            matches.oldMatched[i] = true;
            matches.newMatched[j] = true;
            ++i;
            ++j;
        } else if (cell(i + 1, j) >= cell(i, j + 1)) {
            ++i;
        } else {
            ++j;
        }
    }
    return matches;
}

QList<Range> unmatchedRanges(const QList<Token>& tokens, const std::vector<bool>& matched)
{
    QList<Range> ranges;
    for (qsizetype k = 0; k < tokens.size(); ++k) {
        if (matched[std::size_t(k)])
            continue;
        const Token& token = tokens[k];
        if (!ranges.isEmpty() && ranges.last().start + ranges.last().length == token.start)
            ranges.last().length += token.length;
        else
            ranges.append(Range{token.start, token.length});
    }
    return ranges;
}

QList<Token> chunkTokens(const QStringList& lines)
{
    QList<Token> tokens;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        for (const Token& token : tokenize(lines.at(i), int(i))) {
            if (!token.text.front().isSpace())
                tokens.append(token);
        }
    }
    return tokens;
}

QList<LineRange> unmatchedLineRanges(const QList<Token>& tokens, const std::vector<bool>& matched)
{
    QList<LineRange> ranges;
    bool previousUnmatched = false;
    for (qsizetype k = 0; k < tokens.size(); ++k) {
        const Token& token = tokens[k];
        if (matched[std::size_t(k)]) {
            previousUnmatched = false;
            continue;
        }
        if (previousUnmatched && ranges.last().line == token.line)
            ranges.last().length = token.start + token.length - ranges.last().start;
        else
            ranges.append(LineRange{token.line, token.start, token.length});
        previousUnmatched = true;
    }
    return ranges;
}

bool mostlyUnmatched(const QList<Token>& tokens, const std::vector<bool>& matched)
{
    qsizetype total = 0;
    qsizetype unmatched = 0;
    for (qsizetype k = 0; k < tokens.size(); ++k) {
        total += tokens[k].length;
        if (!matched[std::size_t(k)])
            unmatched += tokens[k].length;
    }
    return unmatched * 10 > total * 6;
}

QList<Range> wholeLine(const QString& line)
{
    if (line.isEmpty())
        return {};
    return {Range{0, int(line.size())}};
}

}

WordDiff wordDiff(const QString& oldLine, const QString& newLine)
{
    if (oldLine == newLine)
        return {};

    const QList<Token> oldTokens = tokenize(oldLine);
    const QList<Token> newTokens = tokenize(newLine);
    if (oldTokens.size() * newTokens.size() > kMaxLcsCells)
        return WordDiff{wholeLine(oldLine), wholeLine(newLine)};

    const Matches matches = longestCommonSubsequence(oldTokens, newTokens);
    return WordDiff{unmatchedRanges(oldTokens, matches.oldMatched), unmatchedRanges(newTokens, matches.newMatched)};
}

ChunkWordDiff chunkWordDiff(const QStringList& oldLines, const QStringList& newLines)
{
    const QList<Token> oldTokens = chunkTokens(oldLines);
    const QList<Token> newTokens = chunkTokens(newLines);
    if (oldTokens.size() * newTokens.size() > kMaxLcsCells)
        return {};

    const Matches matches = longestCommonSubsequence(oldTokens, newTokens);
    if (mostlyUnmatched(oldTokens, matches.oldMatched) || mostlyUnmatched(newTokens, matches.newMatched))
        return {};
    return ChunkWordDiff{unmatchedLineRanges(oldTokens, matches.oldMatched),
                         unmatchedLineRanges(newTokens, matches.newMatched)};
}

}
