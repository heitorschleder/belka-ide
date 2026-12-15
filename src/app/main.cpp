#include "mainwindow.h"

#include <QApplication>
#include <QTimer>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Belka IDE"));
    belka::app::MainWindow window;
    window.show();

    const QStringList args = QApplication::arguments();
    const qsizetype shot = args.indexOf(QStringLiteral("--screenshot"));
    if (shot >= 0 && shot + 1 < args.size()) {
        const QString path = args.at(shot + 1);
        QTimer::singleShot(qEnvironmentVariableIntValue("BELKA_SCREENSHOT_DELAY_MS") > 0 ? qEnvironmentVariableIntValue("BELKA_SCREENSHOT_DELAY_MS") : 3000, &window, [&window, path] {
            window.grab().save(path);
            QApplication::quit();
        });
    }
    return QApplication::exec();
}
