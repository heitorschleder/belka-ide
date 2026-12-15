#include "island.h"

#include <QVBoxLayout>

namespace belka::app {

Island::Island(QWidget* content, QWidget* parent) : QWidget(parent), m_content(content)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(content);
}

QWidget* Island::content() const { return m_content; }
void Island::setRadius(int radius) { m_radius = radius; update(); }
void Island::paintEvent(QPaintEvent* event) { QWidget::paintEvent(event); }
void Island::resizeEvent(QResizeEvent* event) { QWidget::resizeEvent(event); }

}
