#include "codehighlighter.h"

#include <QColor>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <QTextCharFormat>

#include <vector>

namespace belka::diff {

namespace {

constexpr int kInBlockComment = 1;

struct Rule {
    QRegularExpression pattern;
    QTextCharFormat format;
};

QTextCharFormat colorFormat(const char* color, bool bold = false)
{
    QTextCharFormat format;
    format.setForeground(QColor(color));
    if (bold) {
        format.setFontWeight(QFont::Bold);
    }
    return format;
}

const QTextCharFormat& keywordFormat()
{
    static const QTextCharFormat format = colorFormat("#CF8E6D");
    return format;
}

const QTextCharFormat& stringFormat()
{
    static const QTextCharFormat format = colorFormat("#6AAB73");
    return format;
}

const QTextCharFormat& numberFormat()
{
    static const QTextCharFormat format = colorFormat("#2AACB8");
    return format;
}

const QTextCharFormat& commentFormat()
{
    static const QTextCharFormat format = colorFormat("#7A7E85");
    return format;
}

const QTextCharFormat& callFormat()
{
    static const QTextCharFormat format = colorFormat("#56A8F5");
    return format;
}

const QTextCharFormat& annotationFormat()
{
    static const QTextCharFormat format = colorFormat("#B3AE60");
    return format;
}

const QTextCharFormat& keyFormat()
{
    static const QTextCharFormat format = colorFormat("#C77DBB");
    return format;
}

QStringList keywordsFor(Language language)
{
    switch (language) {
    case Language::Cpp:
        return {"alignas", "alignof", "auto", "bool", "break", "case", "catch", "char", "class", "const",
                "constexpr", "continue", "default", "delete", "do", "double", "else", "enum", "explicit",
                "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long",
                "namespace", "new", "noexcept", "nullptr", "operator", "override", "private", "protected",
                "public", "return", "short", "signed", "sizeof", "static", "struct", "switch", "template",
                "this", "throw", "true", "try", "typedef", "typename", "union", "unsigned", "using",
                "virtual", "void", "volatile", "while"};
    case Language::Java:
        return {"abstract", "assert", "boolean", "break", "byte", "case", "catch", "char", "class", "const",
                "continue", "default", "do", "double", "else", "enum", "extends", "false", "final",
                "finally", "float", "for", "goto", "if", "implements", "import", "instanceof", "int",
                "interface", "long", "native", "new", "null", "package", "private", "protected", "public",
                "record", "return", "short", "static", "strictfp", "super", "switch", "synchronized", "this",
                "throw", "throws", "transient", "true", "try", "var", "void", "volatile", "while", "yield"};
    case Language::Kotlin:
        return {"abstract", "as", "break", "by", "catch", "class", "companion", "constructor", "continue",
                "data", "do", "else", "false", "finally", "for", "fun", "if", "import", "in", "init",
                "interface", "internal", "is", "lateinit", "null", "object", "open", "override", "package",
                "private", "protected", "public", "return", "sealed", "super", "suspend", "this", "throw",
                "true", "try", "typealias", "val", "var", "when", "while"};
    case Language::JavaScript:
        return {"async", "await", "break", "case", "catch", "class", "const", "continue", "default", "delete",
                "do", "else", "export", "extends", "false", "finally", "for", "from", "function", "if",
                "import", "in", "instanceof", "let", "new", "null", "of", "return", "super", "switch", "this",
                "throw", "true", "try", "typeof", "undefined", "var", "void", "while", "yield"};
    case Language::TypeScript:
        return {"abstract", "any", "as", "async", "await", "boolean", "break", "case", "catch", "class", "const",
                "continue", "declare", "default", "delete", "do", "else", "enum", "export", "extends", "false",
                "finally", "for", "from", "function", "if", "implements", "import", "in", "instanceof",
                "interface", "keyof", "let", "namespace", "never", "new", "null", "number", "private",
                "protected", "public", "readonly", "return", "string", "super", "switch", "this", "throw",
                "true", "try", "type", "typeof", "undefined", "unknown", "var", "void", "while", "yield"};
    case Language::Python:
        return {"and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del", "elif",
                "else", "except", "False", "finally", "for", "from", "global", "if", "import", "in", "is",
                "lambda", "None", "nonlocal", "not", "or", "pass", "raise", "return", "self", "True", "try",
                "while", "with", "yield"};
    case Language::Go:
        return {"break", "case", "chan", "const", "continue", "default", "defer", "else", "fallthrough", "false",
                "for", "func", "go", "goto", "if", "import", "interface", "map", "nil", "package", "range",
                "return", "select", "struct", "switch", "true", "type", "var"};
    case Language::Rust:
        return {"as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum", "extern",
                "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod", "move", "mut", "pub",
                "ref", "return", "self", "Self", "static", "struct", "super", "trait", "true", "type", "unsafe",
                "use", "where", "while"};
    case Language::Shell:
        return {"case", "do", "done", "elif", "else", "esac", "exit", "export", "fi", "for", "function", "if",
                "in", "local", "readonly", "return", "select", "shift", "source", "then", "unset", "until",
                "while"};
    case Language::Yaml:
        return {"true", "false", "null", "yes", "no", "on", "off"};
    case Language::Json:
        return {"true", "false", "null"};
    case Language::CMake:
        return {"add_executable", "add_library", "else", "elseif", "endforeach", "endfunction", "endif",
                "endmacro", "endwhile", "foreach", "function", "if", "include", "install", "macro", "message",
                "option", "project", "return", "set", "target_link_libraries", "while"};
    case Language::Sql:
        return {"SELECT", "FROM", "WHERE", "JOIN", "LEFT", "RIGHT", "INNER", "OUTER", "ON", "AND", "OR", "NOT",
                "NULL", "INSERT", "INTO", "VALUES", "UPDATE", "SET", "DELETE", "CREATE", "TABLE", "DROP",
                "ALTER", "INDEX", "PRIMARY", "KEY", "FOREIGN", "REFERENCES", "AS", "ORDER", "BY", "GROUP",
                "HAVING", "LIMIT", "UNION", "DISTINCT", "CASE", "WHEN", "THEN", "ELSE", "END", "IN", "IS",
                "LIKE", "BETWEEN", "EXISTS", "WITH", "TRUE", "FALSE"};
    case Language::None:
    case Language::Markdown:
    case Language::Xml:
        return {};
    }
    return {};
}

QString lineCommentFor(Language language)
{
    switch (language) {
    case Language::Cpp:
    case Language::Java:
    case Language::Kotlin:
    case Language::JavaScript:
    case Language::TypeScript:
    case Language::Go:
    case Language::Rust:
        return QStringLiteral("//");
    case Language::Python:
    case Language::Shell:
    case Language::Yaml:
    case Language::CMake:
        return QStringLiteral("#");
    case Language::Sql:
        return QStringLiteral("--");
    case Language::None:
    case Language::Json:
    case Language::Markdown:
    case Language::Xml:
        return {};
    }
    return {};
}

bool hasBlockComments(Language language)
{
    switch (language) {
    case Language::Cpp:
    case Language::Java:
    case Language::Kotlin:
    case Language::JavaScript:
    case Language::TypeScript:
    case Language::Go:
    case Language::Rust:
    case Language::Sql:
        return true;
    default:
        return false;
    }
}

bool hasStrings(Language language)
{
    switch (language) {
    case Language::None:
    case Language::Markdown:
    case Language::Xml:
    case Language::CMake:
        return false;
    default:
        return true;
    }
}

bool hasCalls(Language language)
{
    switch (language) {
    case Language::None:
    case Language::Markdown:
    case Language::Xml:
    case Language::Yaml:
    case Language::Json:
        return false;
    default:
        return true;
    }
}

bool hasAnnotations(Language language)
{
    switch (language) {
    case Language::Java:
    case Language::Kotlin:
    case Language::JavaScript:
    case Language::TypeScript:
    case Language::Python:
        return true;
    default:
        return false;
    }
}

std::vector<Rule> rulesFor(Language language)
{
    std::vector<Rule> rules;

    if (hasCalls(language)) {
        rules.push_back({QRegularExpression(QStringLiteral(R"(\b[A-Za-z_]\w*(?=\s*\())")), callFormat()});
    }
    if (hasAnnotations(language)) {
        rules.push_back({QRegularExpression(QStringLiteral(R"(@\w+)")), annotationFormat()});
    }
    if (language == Language::Cpp) {
        rules.push_back({QRegularExpression(QStringLiteral(R"(^\s*#\s*\w+)")), annotationFormat()});
    }

    const QStringList keywords = keywordsFor(language);
    if (!keywords.isEmpty()) {
        const auto options = language == Language::Sql
            ? QRegularExpression::CaseInsensitiveOption
            : QRegularExpression::NoPatternOption;
        rules.push_back({QRegularExpression(QStringLiteral(R"(\b(?:)") + keywords.join(QLatin1Char('|')) + QStringLiteral(R"()\b)"), options),
                         keywordFormat()});
    }

    if (language != Language::None && language != Language::Markdown) {
        rules.push_back({QRegularExpression(QStringLiteral(R"(\b(?:0[xX][0-9A-Fa-f]+|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)[fFlLuU]?\b)")),
                         numberFormat()});
    }

    if (hasStrings(language)) {
        rules.push_back({QRegularExpression(QStringLiteral(R"("(?:[^"\\]|\\.)*")")), stringFormat()});
        rules.push_back({QRegularExpression(QStringLiteral(R"('(?:[^'\\]|\\.)*')")), stringFormat()});
    }

    switch (language) {
    case Language::Json:
        rules.push_back({QRegularExpression(QStringLiteral(R"("(?:[^"\\]|\\.)*"(?=\s*:))")), keyFormat()});
        break;
    case Language::Yaml:
        rules.push_back({QRegularExpression(QStringLiteral(R"(^\s*-?\s*[\w.\-]+(?=\s*:(?:\s|$)))")), keyFormat()});
        break;
    case Language::Markdown:
        rules.push_back({QRegularExpression(QStringLiteral(R"(^#{1,6}\s.*$)")), colorFormat("#CF8E6D", true)});
        rules.push_back({QRegularExpression(QStringLiteral(R"(`[^`]*`)")), stringFormat()});
        break;
    case Language::Xml:
        rules.push_back({QRegularExpression(QStringLiteral(R"(<!--.*?-->)")), commentFormat()});
        break;
    default:
        break;
    }

    const QString lineComment = lineCommentFor(language);
    if (!lineComment.isEmpty()) {
        rules.push_back({QRegularExpression(QRegularExpression::escape(lineComment) + QStringLiteral(".*")), commentFormat()});
    }

    return rules;
}

}

struct CodeHighlighter::Private {
    Language language = Language::None;
    std::vector<Rule> rules;
    bool blockComments = false;
};

Language languageForFile(const QString& fileName)
{
    const QFileInfo info(fileName);
    if (info.fileName() == QLatin1String("CMakeLists.txt")) {
        return Language::CMake;
    }

    static const QHash<QString, Language> byExtension = {
        {"c", Language::Cpp},          {"cc", Language::Cpp},         {"cpp", Language::Cpp},
        {"cxx", Language::Cpp},        {"h", Language::Cpp},          {"hpp", Language::Cpp},
        {"hxx", Language::Cpp},        {"java", Language::Java},      {"kt", Language::Kotlin},
        {"kts", Language::Kotlin},     {"js", Language::JavaScript},  {"mjs", Language::JavaScript},
        {"cjs", Language::JavaScript}, {"jsx", Language::JavaScript}, {"ts", Language::TypeScript},
        {"tsx", Language::TypeScript}, {"py", Language::Python},      {"go", Language::Go},
        {"rs", Language::Rust},        {"sh", Language::Shell},       {"bash", Language::Shell},
        {"zsh", Language::Shell},      {"yml", Language::Yaml},       {"yaml", Language::Yaml},
        {"json", Language::Json},      {"md", Language::Markdown},    {"markdown", Language::Markdown},
        {"xml", Language::Xml},        {"html", Language::Xml},       {"svg", Language::Xml},
        {"ui", Language::Xml},         {"qrc", Language::Xml},        {"sql", Language::Sql},
        {"cmake", Language::CMake},
    };
    return byExtension.value(info.suffix().toLower(), Language::None);
}

CodeHighlighter::CodeHighlighter(QTextDocument* document, Language language)
    : QSyntaxHighlighter(document), d(std::make_unique<Private>())
{
    d->language = language;
    d->rules = rulesFor(language);
    d->blockComments = hasBlockComments(language);
}

CodeHighlighter::~CodeHighlighter() = default;

Language CodeHighlighter::language() const { return d->language; }

void CodeHighlighter::highlightBlock(const QString& text)
{
    for (const Rule& rule : d->rules) {
        QRegularExpressionMatchIterator it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    setCurrentBlockState(0);
    if (!d->blockComments) {
        return;
    }

    int offset = 0;
    if (previousBlockState() == kInBlockComment) {
        const int end = text.indexOf(QLatin1String("*/"));
        if (end < 0) {
            setFormat(0, text.length(), commentFormat());
            setCurrentBlockState(kInBlockComment);
            return;
        }
        setFormat(0, end + 2, commentFormat());
        offset = end + 2;
    }

    while (true) {
        const int open = text.indexOf(QLatin1String("/*"), offset);
        if (open < 0) {
            break;
        }
        const int close = text.indexOf(QLatin1String("*/"), open + 2);
        if (close < 0) {
            setFormat(open, text.length() - open, commentFormat());
            setCurrentBlockState(kInBlockComment);
            break;
        }
        setFormat(open, close + 2 - open, commentFormat());
        offset = close + 2;
    }
}

}
