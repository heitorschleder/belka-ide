#pragma once

#include <QSyntaxHighlighter>

#include <memory>

namespace belka::diff {

enum class Language { None, Cpp, Java, Kotlin, JavaScript, TypeScript, Python, Go, Rust, Shell, Yaml, Json, Markdown, Xml, Sql, CMake };

Language languageForFile(const QString& fileName);

class CodeHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    CodeHighlighter(QTextDocument* document, Language language);
    ~CodeHighlighter() override;

    Language language() const;

protected:
    void highlightBlock(const QString& text) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
