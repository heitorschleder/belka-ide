#include "review/commentpopover.h"

namespace belka::review {

struct CommentPopover::Private {};

CommentPopover::CommentPopover(QWidget* parent) : QFrame(parent), d(std::make_unique<Private>()) {}
CommentPopover::~CommentPopover() = default;

void CommentPopover::open(const QString&, int, const QString&, const QPoint&) {}
QString CommentPopover::text() const { return {}; }
void CommentPopover::setText(const QString&) {}
void CommentPopover::keyPressEvent(QKeyEvent* event) { QFrame::keyPressEvent(event); }

}
