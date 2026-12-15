#include "mainwindow.h"

#include <QApplication>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Belka IDE"));
    belka::app::MainWindow window;
    window.show();
    return QApplication::exec();
}
