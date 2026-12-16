#include "island.h"

#include "theme/theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace belka::app {

namespace {

class CornerMask : public QWidget {
public:
    explicit CornerMask(int radius, QWidget* parent) : QWidget(parent), radius(radius)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
    }

    void setRadius(int value)
    {
        radius = value;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath outside;
        outside.addRect(QRectF(rect()));
        QPainterPath inside;
        inside.addRoundedRect(QRectF(rect()), radius, radius);
        painter.fillPath(outside.subtracted(inside), theme::chrome);
    }

private:
    int radius;
};

}

Island::Island(QWidget* content, QWidget* parent) : QWidget(parent), m_content(content), m_radius(theme::islandRadius)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(content);

    m_corners = new CornerMask(m_radius, this);
    m_corners->raise();
}

QWidget* Island::content() const { return m_content; }

void Island::setRadius(int radius)
{
    m_radius = radius;
    static_cast<CornerMask*>(m_corners)->setRadius(radius);
    update();
}

void Island::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::island);
    painter.drawRoundedRect(QRectF(rect()), m_radius, m_radius);
}

void Island::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_corners->setGeometry(rect());
    m_corners->raise();
}

}
