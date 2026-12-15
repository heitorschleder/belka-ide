#include "codehighlighter.h"

namespace belka::diff {

struct CodeHighlighter::Private {
    Language language = Language::None;
};

Language languageForFile(const QString&) { return Language::None; }

CodeHighlighter::CodeHighlighter(QTextDocument* document, Language language)
    : QSyntaxHighlighter(document), d(std::make_unique<Private>())
{
    d->language = language;
}

CodeHighlighter::~CodeHighlighter() = default;

Language CodeHighlighter::language() const { return d->language; }

void CodeHighlighter::highlightBlock(const QString&) {}

}
