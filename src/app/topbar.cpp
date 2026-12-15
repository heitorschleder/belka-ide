#include "topbar.h"

namespace belka::app {

struct TopBar::Private {};

TopBar::TopBar(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
TopBar::~TopBar() = default;

void TopBar::setSpaceName(const QString&) {}
void TopBar::setBranch(const QString&) {}
void TopBar::setCounts(int, int, int) {}
void TopBar::setMaximized(bool) {}
void TopBar::mousePressEvent(QMouseEvent* event) { QWidget::mousePressEvent(event); }
void TopBar::mouseDoubleClickEvent(QMouseEvent* event) { QWidget::mouseDoubleClickEvent(event); }

}
