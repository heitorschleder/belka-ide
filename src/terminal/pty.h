#pragma once

#include <QByteArray>
#include <QObject>
#include <QSize>
#include <QStringList>

#include <memory>

namespace belka::terminal {

class Pty : public QObject {
    Q_OBJECT

public:
    explicit Pty(QObject* parent = nullptr);
    ~Pty() override;

    bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory, QSize cells);
    void write(const QByteArray& data);
    void resize(QSize cells);
    void terminate();

    bool isRunning() const;
    qint64 pid() const;

signals:
    void dataReceived(const QByteArray& data);
    void finished(int exitCode);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

}
