#include "diff/unifieddiffview.h"

namespace belka::diff {

struct UnifiedDiffView::Private {
    DiffDocument document;
};

UnifiedDiffView::UnifiedDiffView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
UnifiedDiffView::~UnifiedDiffView() = default;

void UnifiedDiffView::setDocument(const DiffDocument& document) { d->document = document; }
const DiffDocument& UnifiedDiffView::document() const { return d->document; }
int UnifiedDiffView::rowCount() const { return 0; }
int UnifiedDiffView::chunkCount() const { return 0; }
int UnifiedDiffView::currentChunk() const { return -1; }
void UnifiedDiffView::goToChunk(int) {}
void UnifiedDiffView::nextChunk() {}
void UnifiedDiffView::previousChunk() {}

}
