#include "toolrail.h"

namespace belka::app {

struct ToolRail::Private {
    Tool current = Tool::Console;
};

ToolRail::ToolRail(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
ToolRail::~ToolRail() = default;

void ToolRail::setCurrent(Tool tool) { d->current = tool; }
ToolRail::Tool ToolRail::current() const { return d->current; }
void ToolRail::setBadge(Tool, int, const QColor&) {}

}
