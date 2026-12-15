#pragma once

#include <QList>
#include <QObject>
#include <QString>

namespace belka::review {

struct ReviewComment {
    int id = 0;
    QString paneId;
    QString file;
    int line = 0;
    QString lineText;
    QString body;
};

struct PullRequestComment {
    QString path;
    int line = 0;
    QString side;
    QString body;
};

class ReviewSession : public QObject {
    Q_OBJECT

public:
    explicit ReviewSession(QObject* parent = nullptr);

    int add(const QString& paneId, const QString& file, int line, const QString& lineText, const QString& body);
    bool remove(int id);
    void clear(const QString& paneId);

    QList<ReviewComment> comments(const QString& paneId) const;
    QList<ReviewComment> commentsForFile(const QString& paneId, const QString& file) const;
    int count(const QString& paneId) const;

    QString agentPrompt(const QString& paneId) const;
    QList<PullRequestComment> pullRequestComments(const QString& paneId) const;

signals:
    void changed(const QString& paneId);

private:
    QList<ReviewComment> m_comments;
    int m_nextId = 1;
};

}
