#pragma once

#include <QWidget>

#include <memory>

namespace belka::app {

class TopBar : public QWidget {
    Q_OBJECT

public:
    explicit TopBar(QWidget* parent = nullptr);
    ~TopBar() override;

    void setSpaceName(const QString& name);
    void setBranch(const QString& branch);
    void setCounts(int working, int blocked, int done);
    void setMaximized(bool maximized);
    void setServerNotice(const QString& text, bool busy = false);

signals:
    void aboutRequested();
    void spaceMenuRequested(const QPoint& globalPos);
    void counterClicked(int status);
    void serverNoticeClicked();
    void minimizeRequested();
    void maximizeToggled();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
