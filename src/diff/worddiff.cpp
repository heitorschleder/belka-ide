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
};

struct Matches {
    std::vector<bool> oldMatched;
    std::vector<bool> newMatched;
};

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == u'_';
}

QList<Token> tokenize(const QString& line)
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
        tokens.append(Token{start, end - start, view.mid(start, end - start)});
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

    for (std::size_t i = 1; i <= n; ++i) {
        for (std::size_t j = 1; j <= m; ++j) {
            if (oldTokens[qsizetype(i - 1)].text == newTokens[qsizetype(j - 1)].text)
                cell(i, j) = cell(i - 1, j - 1) + 1;
            else
                cell(i, j) = std::max(cell(i - 1, j), cell(i, j - 1));
        }
    }

    Matches matches{std::vector<bool>(n, false), std::vector<bool>(m, false)};
    std::size_t i = n;
    std::size_t j = m;
    while (i > 0 && j > 0) {
        if (oldTokens[qsizetype(i - 1)].text == newTokens[qsizetype(j - 1)].text) {
            matches.oldMatched[i - 1] = true;
            matches.newMatched[j - 1] = true;
            --i;
            --j;
        } else if (cell(i - 1, j) >= cell(i, j - 1)) {
            --i;
        } else {
            --j;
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

ChunkWordDiff chunkWordDiff(const QStringList&, const QStringList&)
{
    return {};
}

}
