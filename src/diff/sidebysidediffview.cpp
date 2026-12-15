#include "diff/sidebysidediffview.h"

namespace belka::diff {

struct SideBySideDiffView::Private {
    DiffDocument document;
};

SideBySideDiffView::SideBySideDiffView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>()) {}
SideBySideDiffView::~SideBySideDiffView() = default;

void SideBySideDiffView::setDocument(const DiffDocument& document) { d->document = document; }
const DiffDocument& SideBySideDiffView::document() const { return d->document; }
int SideBySideDiffView::chunkCount() const { return 0; }
int SideBySideDiffView::currentChunk() const { return -1; }
void SideBySideDiffView::goToChunk(int) {}
void SideBySideDiffView::nextChunk() {}
void SideBySideDiffView::previousChunk() {}

}
