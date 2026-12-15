#pragma once

#include <QWidget>

namespace belka::app {

class Island : public QWidget {
    Q_OBJECT

public:
    explicit Island(QWidget* content, QWidget* parent = nullptr);

    QWidget* content() const;
    void setRadius(int radius);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* m_content = nullptr;
    QWidget* m_corners = nullptr;
    int m_radius = 8;
};

}
