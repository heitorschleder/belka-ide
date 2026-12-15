#include "gittoolview.h"

namespace belka::app {

struct GitToolView::Private {};

GitToolView::GitToolView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
GitToolView::~GitToolView() = default;

void GitToolView::setTargets(const QList<ReviewTarget>&) {}
void GitToolView::showTarget(const QString&) {}
QString GitToolView::currentPaneId() const { return {}; }
QString GitToolView::currentFile() const { return {}; }
int GitToolView::fileCount() const { return 0; }
int GitToolView::reviewedCount() const { return 0; }
void GitToolView::refresh() {}

}
