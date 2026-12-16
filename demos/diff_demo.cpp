#include "app/island.h"
#include "theme/theme.h"
#include "diff/sidebysidediffview.h"

#include <QApplication>
#include <QMainWindow>
#include <QPalette>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <cstring>

using belka::diff::Chunk;
using belka::diff::ChunkKind;
using belka::diff::DiffDocument;

namespace {

DiffDocument buildSample()
{
    DiffDocument doc;
    doc.leftTitle = QStringLiteral("counter.h (antes)");
    doc.rightTitle = QStringLiteral("counter.h (depois)");

    auto same = [&](const QString& line) {
        doc.leftLines.append(line);
        doc.rightLines.append(line);
    };
    auto change = [&](ChunkKind kind, const QStringList& left, const QStringList& right) {
        Chunk chunk;
        chunk.kind = kind;
        chunk.leftStart = static_cast<int>(doc.leftLines.size());
        chunk.leftCount = static_cast<int>(left.size());
        chunk.rightStart = static_cast<int>(doc.rightLines.size());
        chunk.rightCount = static_cast<int>(right.size());
        doc.leftLines.append(left);
        doc.rightLines.append(right);
        doc.chunks.append(chunk);
    };

    same(QStringLiteral("#pragma once"));
    same(QString());
    same(QStringLiteral("#include <cstddef>"));
    same(QStringLiteral("#include <string>"));
    same(QString());
    same(QStringLiteral("namespace demo {"));
    same(QString());
    same(QStringLiteral("class Counter {"));
    same(QStringLiteral("public:"));
    same(QStringLiteral("    explicit Counter(std::size_t start = 0);"));
    same(QStringLiteral("    void increment(std::size_t by = 1);"));
    same(QStringLiteral("    std::size_t value() const;"));
    same(QStringLiteral("    std::string label() const;"));
    same(QString());
    same(QStringLiteral("private:"));
    change(ChunkKind::Modified, {QStringLiteral("    std::size_t limit_ = 10;")},
           {QStringLiteral("    std::size_t limit_ = 20;")});
    same(QStringLiteral("    std::size_t count_ = 0;"));
    same(QStringLiteral("    std::size_t step_ = 1;"));
    same(QString());
    same(QStringLiteral("    bool overflowed() const;"));
    same(QString());
    same(QStringLiteral("    // contadores auxiliares"));
    same(QStringLiteral("    int hits_ = 0;"));
    same(QStringLiteral("    int misses_ = 0;"));
    same(QStringLiteral("    int skips_ = 0;"));
    same(QString());
    same(QStringLiteral("    static std::size_t clamp(std::size_t v, std::size_t limit);"));
    same(QString());
    change(ChunkKind::Added, {},
           {QStringLiteral("    void reset();"),
            QStringLiteral("    void setLimit(std::size_t limit);")});
    same(QString());
    same(QStringLiteral("    std::size_t fallback() const;"));
    same(QString());
    change(ChunkKind::Removed, {QStringLiteral("    void legacyDump() const;")}, {});
    same(QStringLiteral("    void debugPrint() const;"));
    same(QStringLiteral("};"));
    same(QString());
    same(QStringLiteral("} // namespace demo"));
    same(QString());
    same(QStringLiteral("// fim do cabecalho de exemplo"));
    same(QString());
    same(QStringLiteral("namespace demo::detail {"));
    same(QString());
    same(QStringLiteral("inline std::size_t cap(std::size_t v) {"));
    same(QStringLiteral("    return v;"));
    same(QStringLiteral("}"));
    same(QString());
    same(QStringLiteral("} // namespace demo::detail"));
    same(QString());
    same(QStringLiteral("// ultimo bloco comum"));
    same(QStringLiteral("// fim"));
    change(ChunkKind::Modified,
           {QStringLiteral("inline bool ready(int a, int b) {"),
            QStringLiteral("    return a > b;"),
            QStringLiteral("}")},
           {QStringLiteral("inline bool ready(int a, int b, int c) {"),
            QStringLiteral("    return a > b && b > c;"),
            QStringLiteral("}")});
    same(QString());
    change(ChunkKind::Modified,
           {QStringLiteral("inline int sum(int first, int second, int third) {"),
            QStringLiteral("    return first + second + third;"),
            QStringLiteral("}")},
           {QStringLiteral("inline int sum("),
            QStringLiteral("    int first,"),
            QStringLiteral("    int second,"),
            QStringLiteral("    int third"),
            QStringLiteral(") {"),
            QStringLiteral("    return first + second + third * 2;"),
            QStringLiteral("}")});
    same(QString());
    change(ChunkKind::Removed, {QStringLiteral("// nota antiga")}, {});
    same(QString());
    change(ChunkKind::Added, {}, {QStringLiteral("// nota nova")});
    same(QStringLiteral("// fim do arquivo"));
    return doc;
}

}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    QString screenshot;
    int chunk = 0;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0) {
            screenshot = QString::fromLocal8Bit(argv[i + 1]);
        } else if (std::strcmp(argv[i], "--chunk") == 0) {
            chunk = QString::fromLocal8Bit(argv[i + 1]).toInt();
        }
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Belka diff demo"));
    window.resize(1300, 800);
    QPalette pal = window.palette();
    pal.setColor(QPalette::Window, belka::theme::chrome);
    window.setPalette(pal);

    auto* view = new belka::diff::SideBySideDiffView;
    auto* central = new QWidget(&window);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(belka::theme::islandGap, belka::theme::islandGap, belka::theme::islandGap,
                               belka::theme::islandGap);
    layout->addWidget(new belka::app::Island(view, central));
    window.setCentralWidget(central);
    QObject::connect(view, &belka::diff::SideBySideDiffView::currentChunkChanged, &window,
                     [&window](int index, int count) {
                         window.statusBar()->showMessage(
                             count == 0 ? QStringLiteral("sem diferencas")
                                        : QStringLiteral("diferenca %1 de %2").arg(index + 1).arg(count));
                     });
    view->setDocument(buildSample());

    window.show();

    if (!screenshot.isEmpty()) {
        QTimer::singleShot(500, [&window, view, screenshot, chunk] {
            view->goToChunk(chunk);
            window.grab().save(screenshot);
            QApplication::quit();
        });
    }

    return app.exec();
}
