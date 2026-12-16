#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <utility>

namespace belka::git {

struct ScanRequest {
    ScanRequest(QString paneId, QString cwd, QString baseRef = {})
        : paneId(std::move(paneId)), cwd(std::move(cwd)), baseRef(std::move(baseRef))
    {
    }

    QString paneId;
    QString cwd;
    QString baseRef;
};

struct WorktreeInfo {
    QString paneId;
    QString worktree;
    QString branch;
    QString baseRef;
    int changedFiles = 0;
    QString error;
};

QString defaultBaseRef(const QString& repositoryPath);
WorktreeInfo scanWorktree(const ScanRequest& request);

class WorktreeScanner : public QObject {
    Q_OBJECT

public:
    explicit WorktreeScanner(QObject* parent = nullptr);
    ~WorktreeScanner() override;

    void scan(const QList<ScanRequest>& requests);
    bool isBusy() const;

signals:
    void finished(const QList<belka::git::WorktreeInfo>& results);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
