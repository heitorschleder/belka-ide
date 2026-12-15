#include "terminal/terminalwidget.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QTextStream>
#include <QTimer>

#include <cstdlib>

using belka::terminal::TerminalWidget;

namespace {

int runBench()
{
    constexpr int kLines = 2000;
    constexpr int kColumns = 200;
    constexpr int kRepaintEvery = 20;

    QMainWindow window;
    auto* terminal = new TerminalWidget(&window);
    window.setCentralWidget(terminal);
    window.resize(1600, 900);
    window.show();
    QCoreApplication::processEvents();

    QElapsedTimer total;
    total.start();
    qint64 repaintNs = 0;
    int repaints = 0;
    for (int line = 0; line < kLines; ++line) {
        QByteArray text;
        for (int col = 0; col < kColumns; ++col) {
            text += "\x1b[3" + QByteArray::number((col / 10 + line) % 8) + 'm';
            text += static_cast<char>('a' + col % 26);
        }
        text += "\r\n";
        terminal->feed(text);
        if ((line + 1) % kRepaintEvery == 0) {
            QElapsedTimer repaintTimer;
            repaintTimer.start();
            terminal->repaint();
            repaintNs += repaintTimer.nsecsElapsed();
            ++repaints;
        }
    }

    QTextStream out(stdout);
    out << "total_ms=" << total.elapsed() << '\n';
    out << "repaints=" << repaints << '\n';
    out << "avg_repaint_ms=" << (static_cast<double>(repaintNs) / repaints / 1e6) << '\n';
    return 0;
}

}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    const QStringList args = QCoreApplication::arguments();
    if (args.size() >= 2 && args.at(1) == QLatin1String("--bench")) {
        return runBench();
    }
    QString screenshot;
    int index = 1;
    if (args.size() >= 3 && args.at(1) == QLatin1String("--screenshot")) {
        screenshot = args.at(2);
        index = 3;
    }

    QString program;
    QStringList programArgs;
    if (args.size() > index) {
        program = args.at(index);
        programArgs = args.mid(index + 1);
    } else {
        program = qEnvironmentVariable("SHELL", QStringLiteral("/bin/bash"));
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Belka terminal demo"));
    window.resize(1000, 600);
    auto* terminal = new TerminalWidget(&window);
    window.setCentralWidget(terminal);
    QObject::connect(terminal, &TerminalWidget::finished, &window, &QWidget::close);
    window.show();

    QTimer::singleShot(0, terminal, [terminal, program, programArgs] {
        terminal->start(program, programArgs);
    });

    if (!screenshot.isEmpty()) {
        QTimer::singleShot(1500, &window, [&window, &app, screenshot] {
            window.grab().save(screenshot);
            app.quit();
        });
    }

    return app.exec();
}
