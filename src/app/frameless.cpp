#include "frameless.h"

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QAbstractButton>
#include <QLineEdit>
#include <QWidget>
#include <QWindow>

namespace belka::app {

namespace {

Qt::CursorShape cursorFor(Qt::Edges edges)
{
    if (edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge)) {
        return Qt::SizeFDiagCursor;
    }
    if (edges == (Qt::RightEdge | Qt::TopEdge) || edges == (Qt::LeftEdge | Qt::BottomEdge)) {
        return Qt::SizeBDiagCursor;
    }
    if (edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge)) {
        return Qt::SizeHorCursor;
    }
    return Qt::SizeVerCursor;
}

bool isResizeCursor(Qt::CursorShape shape)
{
    return shape == Qt::SizeHorCursor || shape == Qt::SizeVerCursor
        || shape == Qt::SizeFDiagCursor || shape == Qt::SizeBDiagCursor;
}

}

FramelessResizer::FramelessResizer(QWidget* window, int border) : QObject(window), m_window(window), m_border(border)
{
    qApp->installEventFilter(this);
}

bool FramelessResizer::eventFilter(QObject* watched, QEvent* event)
{
    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget || widget->window() != m_window) {
        return false;
    }
    if (qobject_cast<QAbstractButton*>(widget) || qobject_cast<QLineEdit*>(widget)) {
        return false;
    }

    if (event->type() == QEvent::MouseMove) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->buttons() != Qt::NoButton) {
            return false;
        }
        const Qt::Edges edges = edgesAt(m_window->mapFromGlobal(mouse->globalPosition().toPoint()));
        if (edges != Qt::Edges()) {
            m_window->setCursor(cursorFor(edges));
        } else if (isResizeCursor(m_window->cursor().shape())) {
            m_window->unsetCursor();
        }
        return false;
    }

    if (event->type() == QEvent::MouseButtonPress) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        const Qt::Edges edges = edgesAt(m_window->mapFromGlobal(mouse->globalPosition().toPoint()));
        if (mouse->button() == Qt::LeftButton && edges != Qt::Edges() && m_window->windowHandle()) {
            m_window->windowHandle()->startSystemResize(edges);
            return true;
        }
    }

    return false;
}

Qt::Edges FramelessResizer::edgesAt(const QPoint& windowPos) const
{
    Qt::Edges edges;
    if (m_window->isMaximized() || m_window->isFullScreen()) {
        return edges;
    }

    const int width = m_window->width();
    const int height = m_window->height();
    if (windowPos.x() < m_border) {
        edges |= Qt::LeftEdge;
    }
    if (windowPos.x() >= width - m_border) {
        edges |= Qt::RightEdge;
    }
    if (windowPos.y() < m_border) {
        edges |= Qt::TopEdge;
    }
    if (windowPos.y() >= height - m_border) {
        edges |= Qt::BottomEdge;
    }
    return edges;
}

}
