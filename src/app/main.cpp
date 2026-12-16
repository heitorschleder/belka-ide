#include "mainwindow.h"
#include "splashscreen.h"
#include "theme.h"

#include <QApplication>
#include <QSettings>
#include <QTimer>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Belka IDE"));
    QApplication::setApplicationVersion(QStringLiteral(BELKA_VERSION));
    belka::theme::loadBundledFonts();

    const QStringList args = QApplication::arguments();
    const qsizetype shot = args.indexOf(QStringLiteral("--screenshot"));
    const bool screenshot = shot >= 0 && shot + 1 < args.size();
    const bool useSplash = !screenshot
        && QSettings(QStringLiteral("belka"), QStringLiteral("belka-ide"))
               .value(QStringLiteral("appearance/splash"), true)
               .toBool();

    belka::app::SplashScreen splash;
    if (useSplash) {
        splash.show();
        QApplication::processEvents();
    }

    belka::app::MainWindow window;
    if (useSplash) {
        QObject::connect(&splash, &belka::app::SplashScreen::finished, &window, &QWidget::show);
        splash.bind(window.backend());
    } else {
        window.show();
    }

    if (screenshot) {
        const QString path = args.at(shot + 1);
        QTimer::singleShot(qEnvironmentVariableIntValue("BELKA_SCREENSHOT_DELAY_MS") > 0 ? qEnvironmentVariableIntValue("BELKA_SCREENSHOT_DELAY_MS") : 3000, &window, [&window, path] {
            window.grab().save(path);
            QApplication::quit();
        });
    }
    return QApplication::exec();
}
