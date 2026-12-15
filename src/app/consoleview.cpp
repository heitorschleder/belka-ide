#include "consoleview.h"

namespace belka::app {

struct ConsoleView::Private {};

ConsoleView::ConsoleView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
ConsoleView::~ConsoleView() = default;

void ConsoleView::setAttachEnabled(bool) {}
void ConsoleView::setSnapshot(const herdr::Snapshot&) {}
void ConsoleView::setAgentStatus(const QString&, herdr::AgentStatus) {}
void ConsoleView::setChangeCounts(const QHash<QString, int>&) {}
void ConsoleView::setBranches(const QHash<QString, QString>&) {}
QString ConsoleView::currentWorkspaceId() const { return {}; }
QString ConsoleView::currentPaneId() const { return {}; }
void ConsoleView::selectWorkspace(const QString&) {}
void ConsoleView::selectAgent(const QString&) {}

}
