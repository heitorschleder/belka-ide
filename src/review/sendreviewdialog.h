#pragma once

#include "review/reviewsession.h"

#include <QDialog>

#include <memory>

namespace belka::review {

class SendReviewDialog : public QDialog {
    Q_OBJECT

public:
    enum class Destination { Agent, PullRequest };

    SendReviewDialog(const ReviewSession& session, const QString& paneId, const QString& agentName,
                     bool agentBlocked, QWidget* parent = nullptr);
    ~SendReviewDialog() override;

    Destination destination() const;
    void setDestination(Destination destination);
    int pullRequestNumber() const;
    void setPullRequestNumber(int number);
    QString previewText() const;
    bool canSend() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
