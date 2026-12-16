#include "terminal/terminalwidget.h"
#include "theme/theme.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QEventLoop>
#include <QKeyEvent>
#include <QStringList>
#include <QTest>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using belka::terminal::TerminalWidget;
using belka::theme::monoFont;

namespace {

constexpr int kWidth = 1000;
constexpr int kHeight = 700;
constexpr int kRuns = 3;
constexpr int kEchoSamples = 20;
constexpr int kSeqLines = 200000;

class PaintGate : public QObject {
public:
    PaintGate(const TerminalWidget& terminal, QString token) : terminal_(terminal), token_(std::move(token)) {}

    bool wait(int timeoutMs)
    {
        QApplication::instance()->installEventFilter(this);
        QTimer::singleShot(timeoutMs, &loop_, &QEventLoop::quit);
        loop_.exec();
        QApplication::instance()->removeEventFilter(this);
        return hit_;
    }

protected:
    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() == QEvent::Paint && obj->isWidgetType()) {
            auto* w = static_cast<QWidget*>(obj);
            if ((w == &terminal_ || terminal_.isAncestorOf(w)) && terminal_.screenText().contains(token_)) {
                hit_ = true;
                loop_.quit();
            }
        }
        return QObject::eventFilter(obj, event);
    }

private:
    const TerminalWidget& terminal_;
    QString token_;
    QEventLoop loop_;
    bool hit_ = false;
};

bool waitForPaint(const TerminalWidget& terminal, const QString& token, int timeoutMs)
{
    PaintGate gate(terminal, token);
    return gate.wait(timeoutMs);
}

double selfCpuMs()
{
    std::ifstream file("/proc/self/stat");
    std::string line;
    std::getline(file, line);
    const auto close = line.rfind(')');
    std::istringstream rest(line.substr(close + 2));
    std::string field;
    double utime = 0;
    double stime = 0;
    for (int index = 0; rest >> field; ++index) {
        if (index == 11)
            utime = std::stod(field);
        if (index == 12) {
            stime = std::stod(field);
            break;
        }
    }
    const double ticksPerSecond = static_cast<double>(sysconf(_SC_CLK_TCK));
    return (utime + stime) * 1000.0 / ticksPerSecond;
}

double median(std::vector<double> values)
{
    if (values.empty())
        return -1;
    std::sort(values.begin(), values.end());
    const auto mid = values.size() / 2;
    return values.size() % 2 ? values[mid] : (values[mid - 1] + values[mid]) / 2.0;
}

void typeText(TerminalWidget& terminal, const QString& text)
{
    for (const QChar ch : text)
        QTest::keyClick(&terminal, ch.toLatin1());
}

void pressEnter(TerminalWidget& terminal)
{
    QTest::keyClick(&terminal, Qt::Key_Return);
}

}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    belka::theme::loadBundledFonts();
    const QString label = QStringLiteral("belka");

    QWidget window;
    window.setWindowTitle(QStringLiteral("termbench ") + label);
    window.resize(kWidth, kHeight);
    auto* layout = new QVBoxLayout(&window);
    layout->setContentsMargins(0, 0, 0, 0);

    TerminalWidget terminal;
    terminal.setFont(monoFont(10));
    layout->addWidget(&terminal);
    window.show();
    QTest::qWait(500);
    terminal.setFocus();
    terminal.start(QStringLiteral("/bin/bash"),
                   {QStringLiteral("--norc"), QStringLiteral("--noprofile"), QStringLiteral("-i")},
                   qEnvironmentVariable("HOME"));

    typeText(terminal, QStringLiteral("echo __BEL''KA_READY__"));
    pressEnter(terminal);
    if (!waitForPaint(terminal, QStringLiteral("__BELKA_READY__"), 15000)) {
        std::printf("%s: shell nao ficou pronto\n", label.toUtf8().constData());
        return 1;
    }
    QTest::qWait(300);

    std::vector<double> throughputMs;
    std::vector<double> cpuPercent;
    std::vector<double> echoRunMedians;
    for (int run = 1; run <= kRuns; ++run) {
        const QString marker = QStringLiteral("__BELKA_SEQ%1__").arg(run);
        const QString command = QStringLiteral("seq 1 %1; echo __BEL''KA_SEQ%2__").arg(kSeqLines).arg(run);
        const double cpuBefore = selfCpuMs();
        QElapsedTimer timer;
        timer.start();
        typeText(terminal, command);
        pressEnter(terminal);
        const bool done = waitForPaint(terminal, marker, 300000);
        const double elapsed = static_cast<double>(timer.nsecsElapsed()) / 1e6;
        const double cpu = selfCpuMs() - cpuBefore;
        if (!done) {
            std::printf("%s: seq nao terminou na rodada %d\n", label.toUtf8().constData(), run);
            return 1;
        }
        throughputMs.push_back(elapsed);
        cpuPercent.push_back(cpu / elapsed * 100.0);
        std::printf("%s seq run=%d wall_ms=%.0f cpu_ms=%.0f cpu_pct=%.1f\n", label.toUtf8().constData(), run, elapsed,
                    cpu, cpu / elapsed * 100.0);
        if (run == 1)
            window.grab().save(qEnvironmentVariable("BELKA_BENCH_DIR", ".") + QStringLiteral("/%1-after-seq.png").arg(label));
        QTest::qWait(300);
    }

    for (int run = 1; run <= kRuns; ++run) {
        std::vector<double> samples;
        for (int k = 1; k <= kEchoSamples; ++k) {
            const QString token = QStringLiteral("q%1z").arg(run * 100 + k);
            typeText(terminal, token.left(token.size() - 1));
            QTest::qWait(20);
            QElapsedTimer timer;
            timer.start();
            QTest::keyClick(&terminal, token.at(token.size() - 1).toLatin1());
            if (waitForPaint(terminal, token, 5000))
                samples.push_back(static_cast<double>(timer.nsecsElapsed()) / 1e6);
            QTest::keyClick(&terminal, Qt::Key_U, Qt::ControlModifier);
            QTest::qWait(30);
        }
        const double m = median(samples);
        echoRunMedians.push_back(m);
        std::printf("%s echo run=%d n=%zu median_ms=%.1f\n", label.toUtf8().constData(), run, samples.size(), m);
    }

    std::printf("%s RESUMO throughput_median_ms=%.0f cpu_median_pct=%.1f echo_median_ms=%.1f\n",
                label.toUtf8().constData(), median(throughputMs), median(cpuPercent), median(echoRunMedians));
    window.close();
    return 0;
}
