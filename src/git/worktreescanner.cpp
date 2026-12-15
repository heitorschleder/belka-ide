#include "git/worktreescanner.h"

namespace belka::git {

QString defaultBaseRef(const QString&) { return {}; }
WorktreeInfo scanWorktree(const ScanRequest& request) { return {request.paneId, {}, {}, {}, 0, {}}; }

struct WorktreeScanner::Private {};

WorktreeScanner::WorktreeScanner(QObject* parent) : QObject(parent), d(std::make_unique<Private>()) {}
WorktreeScanner::~WorktreeScanner() = default;

void WorktreeScanner::scan(const QList<ScanRequest>&) {}
bool WorktreeScanner::isBusy() const { return false; }

}
