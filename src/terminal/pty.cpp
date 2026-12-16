#include "terminal/pty.h"

#include <QSocketNotifier>

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <functional>
#include <map>
#include <poll.h>
#include <pthread.h>
#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <string>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace belka::terminal {

namespace {

constexpr std::size_t kReadChunk = 65536;
constexpr int kWriteRetryMs = 100;
constexpr int kWriteMaxRetries = 20;

bool drainMaster(int fd, const std::function<void(const QByteArray&)>& onChunk)
{
    std::vector<char> buffer(kReadChunk);
    for (;;) {
        const ssize_t n = ::read(fd, buffer.data(), buffer.size());
        if (n > 0) {
            onChunk(QByteArray(buffer.data(), static_cast<qsizetype>(n)));
            continue;
        }
        if (n == 0) {
            return true;
        }
        if (errno == EINTR) {
            continue;
        }
        return errno != EAGAIN && errno != EWOULDBLOCK;
    }
}

std::vector<QByteArray> childEnvironment(const std::vector<std::pair<QByteArray, QByteArray>>& extra)
{
    std::map<QByteArray, QByteArray> values;
    for (char** entry = environ; entry && *entry; ++entry) {
        const QByteArray keyValue(*entry);
        const qsizetype separator = keyValue.indexOf('=');
        if (separator > 0) {
            values[keyValue.left(separator)] = keyValue.mid(separator + 1);
        }
    }
    values["TERM"] = "xterm-256color";
    values["COLORTERM"] = "truecolor";
    for (const auto& [key, value] : extra) {
        values[key] = value;
    }
    std::vector<QByteArray> result;
    result.reserve(values.size());
    for (const auto& [key, value] : values) {
        result.push_back(key + '=' + value);
    }
    return result;
}

void resetSignalsForChild(const sigset_t& mask)
{
    struct sigaction defaultAction {};
    defaultAction.sa_handler = SIG_DFL;
    for (int sig = 1; sig < NSIG; ++sig) {
        if (sig != SIGKILL && sig != SIGSTOP) {
            ::sigaction(sig, &defaultAction, nullptr);
        }
    }
    ::sigprocmask(SIG_SETMASK, &mask, nullptr);
}

}

struct Pty::Private {
    int masterFd = -1;
    pid_t pid = -1;
    QSocketNotifier* notifier = nullptr;
    bool running = false;
    std::vector<std::pair<QByteArray, QByteArray>> extraEnvironment;
};

Pty::Pty(QObject* parent) : QObject(parent), d(std::make_unique<Private>()) {}

Pty::~Pty()
{
    delete d->notifier;
    d->notifier = nullptr;
    if (d->running) {
        ::kill(d->pid, SIGKILL);
        ::waitpid(d->pid, nullptr, 0);
    }
    if (d->masterFd >= 0) {
        ::close(d->masterFd);
    }
}

void Pty::setExtraEnvironment(const QStringList& keyValues)
{
    d->extraEnvironment.clear();
    for (const QString& keyValue : keyValues) {
        const qsizetype separator = keyValue.indexOf(QLatin1Char('='));
        if (separator <= 0) {
            continue;
        }
        d->extraEnvironment.emplace_back(keyValue.left(separator).toLocal8Bit(), keyValue.mid(separator + 1).toLocal8Bit());
    }
}

bool Pty::start(const QString& program, const QStringList& arguments, const QString& workingDirectory, QSize cells)
{
    struct winsize ws {};
    ws.ws_col = static_cast<unsigned short>(cells.width());
    ws.ws_row = static_cast<unsigned short>(cells.height());

    std::vector<QByteArray> argStore;
    argStore.push_back(program.toLocal8Bit());
    for (const QString& argument : arguments) {
        argStore.push_back(argument.toLocal8Bit());
    }
    std::vector<char*> argv;
    argv.reserve(argStore.size() + 1);
    for (QByteArray& argument : argStore) {
        argv.push_back(argument.data());
    }
    argv.push_back(nullptr);
    const QByteArray cwd = workingDirectory.toLocal8Bit();
    std::vector<QByteArray> envStore = childEnvironment(d->extraEnvironment);
    std::vector<char*> envp;
    envp.reserve(envStore.size() + 1);
    for (QByteArray& entry : envStore) {
        envp.push_back(entry.data());
    }
    envp.push_back(nullptr);

    sigset_t all {};
    sigset_t previous {};
    sigfillset(&all);
    pthread_sigmask(SIG_BLOCK, &all, &previous);
    const pid_t child = forkpty(&d->masterFd, nullptr, nullptr, &ws);
    if (child == 0) {
        resetSignalsForChild(previous);
        if (!cwd.isEmpty()) {
            ::chdir(cwd.constData());
        }
        environ = envp.data();
        ::execvp(argv[0], argv.data());
        ::_exit(127);
    }
    pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    if (child == -1) {
        return false;
    }

    d->pid = child;
    ::fcntl(d->masterFd, F_SETFL, O_NONBLOCK);
    d->notifier = new QSocketNotifier(d->masterFd, QSocketNotifier::Read, this);
    d->running = true;

    connect(d->notifier, &QSocketNotifier::activated, this, [this] {
        const bool closed = drainMaster(d->masterFd, [this](const QByteArray& chunk) { emit dataReceived(chunk); });
        if (!closed) {
            return;
        }
        d->notifier->setEnabled(false);
        d->notifier->deleteLater();
        d->notifier = nullptr;

        int status = 0;
        ::waitpid(d->pid, &status, 0);
        d->running = false;
        ::close(d->masterFd);
        d->masterFd = -1;
        emit finished(WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
    });

    return true;
}

void Pty::write(const QByteArray& data)
{
    if (!d->running) {
        return;
    }
    qsizetype offset = 0;
    int stalls = 0;
    while (offset < data.size()) {
        const ssize_t n = ::write(d->masterFd, data.constData() + offset, static_cast<std::size_t>(data.size() - offset));
        if (n > 0) {
            offset += n;
            stalls = 0;
        } else if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            if (++stalls > kWriteMaxRetries) {
                return;
            }
            pollfd pfd {d->masterFd, POLLOUT, 0};
            ::poll(&pfd, 1, kWriteRetryMs);
        } else {
            return;
        }
    }
}

void Pty::resize(QSize cells)
{
    if (!d->running) {
        return;
    }
    struct winsize ws {};
    ws.ws_col = static_cast<unsigned short>(cells.width());
    ws.ws_row = static_cast<unsigned short>(cells.height());
    ::ioctl(d->masterFd, TIOCSWINSZ, &ws);
}

void Pty::terminate()
{
    if (d->running) {
        ::kill(d->pid, SIGHUP);
    }
}

bool Pty::isRunning() const { return d->running; }
qint64 Pty::pid() const { return d->pid; }
int Pty::masterFd() const { return d->masterFd; }

}
