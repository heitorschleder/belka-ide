#pragma once

#include <QList>
#include <QString>
#include <QWidget>

#include <memory>
#include <utility>

class QHideEvent;
class QShowEvent;

namespace belka::app {

struct ReviewTarget {
    ReviewTarget() = default;
    ReviewTarget(QString paneId, QString name, QString worktree, QString baseRef, QString branch = {},
                 int changedFiles = 0)
        : paneId(std::move(paneId)),
          name(std::move(name)),
          worktree(std::move(worktree)),
          baseRef(std::move(baseRef)),
          branch(std::move(branch)),
          changedFiles(changedFiles)
    {
    }

    QString paneId;
    QString name;
    QString worktree;
    QString baseRef;
    QString branch;
    int changedFiles = 0;
};

struct PromptAgent {
    QString paneId;
    QString name;
    bool blocked = false;
};

class GitToolView : public QWidget {
    Q_OBJECT

public:
    explicit GitToolView(QWidget* parent = nullptr);
    ~GitToolView() override;

    void setTargets(const QList<ReviewTarget>& targets);
    void showTarget(const QString& paneId);
    QString currentPaneId() const;
    QString currentFile() const;
    int fileCount() const;
    int reviewedCount() const;
    void refresh();
    void setPendingCommentCount(int count);
    void setUnsupported(bool unsupported);
    void setPromptAgents(const QList<PromptAgent>& agents);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

signals:
    void backToConsoleRequested(const QString& paneId);
    void commentRequested(const QString& file, int line, const QString& lineText, const QPoint& globalPos);
    void currentTargetChanged(const QString& paneId);
    void sendReviewRequested(const QString& paneId);
    void approveRequested(const QString& paneId);
    void addWorktreeRequested();
    void clearWorktreeRequested(const QString& worktree);
    void setWorktreePromptRequested(const QString& paneId);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
