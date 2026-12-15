#include "terminal/terminalwidget.h"

#include <QApplication>
#include <QMainWindow>
#include <QTimer>

#include <cstdlib>

using belka::terminal::TerminalWidget;

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    const QStringList args = QCoreApplication::arguments();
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
