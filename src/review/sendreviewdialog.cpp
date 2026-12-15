#include "review/sendreviewdialog.h"

namespace belka::review {

struct SendReviewDialog::Private {};

SendReviewDialog::SendReviewDialog(const ReviewSession&, const QString&, const QString&, bool, QWidget* parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
}
SendReviewDialog::~SendReviewDialog() = default;

SendReviewDialog::Destination SendReviewDialog::destination() const { return Destination::Agent; }
void SendReviewDialog::setDestination(Destination) {}
int SendReviewDialog::pullRequestNumber() const { return 0; }
void SendReviewDialog::setPullRequestNumber(int) {}
QString SendReviewDialog::previewText() const { return {}; }
bool SendReviewDialog::canSend() const { return false; }

}
