#pragma once

#include "diff/codehighlighter.h"

#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>

namespace belka::diff {

inline void setDocumentText(QTextDocument* document, const QString& text, const QTextBlockFormat& format)
{
    document->clear();
    QTextCursor cursor(document);
    cursor.setBlockFormat(format);
    cursor.insertText(text);
}

inline void applySyntaxFormats(QTextDocument* document, const QString& text, Language language)
{
    QTextDocument scratch;
    scratch.setPlainText(text);
    CodeHighlighter highlighter(&scratch, language);
    highlighter.rehighlight();
    QTextBlock source = scratch.firstBlock();
    for (QTextBlock block = document->firstBlock(); block.isValid() && source.isValid();
         block = block.next(), source = source.next()) {
        block.layout()->setFormats(source.textFormats());
    }
    document->markContentsDirty(0, document->characterCount());
}

}
