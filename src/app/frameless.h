#pragma once

#include <QObject>

class QWidget;

namespace belka::app {

class FramelessResizer : public QObject {
    Q_OBJECT

public:
    explicit FramelessResizer(QWidget* window, int border = 6);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    Qt::Edges edgesAt(const QPoint& windowPos) const;

    QWidget* m_window;
    int m_border;
};

}
