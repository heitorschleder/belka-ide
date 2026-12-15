#include "frameless.h"

#include <QWidget>

namespace belka::app {

FramelessResizer::FramelessResizer(QWidget* window, int border) : QObject(window), m_window(window), m_border(border) {}

bool FramelessResizer::eventFilter(QObject*, QEvent*) { return false; }
Qt::Edges FramelessResizer::edgesAt(const QPoint&) const { return {}; }

}
