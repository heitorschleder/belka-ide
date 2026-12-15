#include "mainwindow.h"

namespace belka::app {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Belka IDE"));
    resize(1400, 900);
}

}
