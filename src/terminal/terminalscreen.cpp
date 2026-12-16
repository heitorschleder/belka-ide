#include "terminal/terminalscreen.h"

namespace belka::terminal {

struct TerminalScreen::Private {
    QSize cells;
};

TerminalScreen::TerminalScreen(QSize cells, int) : d(std::make_unique<Private>()) { d->cells = cells; }
TerminalScreen::~TerminalScreen() = default;
void TerminalScreen::feed(const QByteArray&) {}
void TerminalScreen::resize(QSize cells) { d->cells = cells; }
QSize TerminalScreen::size() const { return d->cells; }
QStringList TerminalScreen::lines() const { return {}; }
QStringList TerminalScreen::scrollbackLines(int) const { return {}; }
QPoint TerminalScreen::cursor() const { return {}; }
QString TerminalScreen::title() const { return {}; }
bool TerminalScreen::altScreen() const { return false; }
QByteArray TerminalScreen::redraw(int) const { return {}; }
QByteArray TerminalScreen::takeOutputToPty() { return {}; }

}
