#pragma once

#include <QSize>
#include <QStringList>
#include <QWidget>

#include <memory>

namespace belka::terminal {

class TerminalWidget : public QWidget {
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget* parent = nullptr);
    ~TerminalWidget() override;

    bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory = {});
    void terminate();

    QSize gridSize() const;
    QString screenText() const;
    void feed(const QByteArray& bytes);

signals:
    void finished(int exitCode);
    void titleChanged(const QString& title);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
