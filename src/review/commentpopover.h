#pragma once

#include <QFrame>

#include <memory>

namespace belka::review {

class CommentPopover : public QFrame {
    Q_OBJECT

public:
    explicit CommentPopover(QWidget* parent = nullptr);
    ~CommentPopover() override;

    void open(const QString& file, int line, const QString& lineText, const QPoint& globalPos);
    QString text() const;
    void setText(const QString& text);

signals:
    void submitted(const QString& file, int line, const QString& lineText, const QString& body);
    void cancelled();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
