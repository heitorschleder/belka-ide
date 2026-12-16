#pragma once

#include <QByteArray>
#include <QPoint>
#include <QSize>
#include <QStringList>

#include <memory>

namespace belka::terminal {

class TerminalScreen {
public:
    explicit TerminalScreen(QSize cells = {80, 24}, int scrollbackLimit = 5000);
    ~TerminalScreen();

    void feed(const QByteArray& bytes);
    void resize(QSize cells);
    QSize size() const;

    QStringList lines() const;
    QStringList scrollbackLines(int max) const;
    QPoint cursor() const;
    QString title() const;
    bool altScreen() const;

    QByteArray redraw(int scrollbackMax = 1000) const;

    QByteArray takeOutputToPty();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
