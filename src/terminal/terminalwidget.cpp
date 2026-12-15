#include "terminal/terminalwidget.h"

namespace belka::terminal {

struct TerminalWidget::Private {};

TerminalWidget::TerminalWidget(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
TerminalWidget::~TerminalWidget() = default;

bool TerminalWidget::start(const QString&, const QStringList&, const QString&) { return false; }
void TerminalWidget::terminate() {}
QSize TerminalWidget::gridSize() const { return {}; }
QString TerminalWidget::screenText() const { return {}; }
void TerminalWidget::feed(const QByteArray&) {}

void TerminalWidget::paintEvent(QPaintEvent*) {}
void TerminalWidget::resizeEvent(QResizeEvent*) {}
void TerminalWidget::keyPressEvent(QKeyEvent*) {}
bool TerminalWidget::focusNextPrevChild(bool) { return false; }

}
