#include "app/mainwindow.h"

#include <QLabel>
#include <QSettings>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

namespace app = belka::app;

class TstMainWindow : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void statusMessageIsClearedAfterTimeout();
    void statusMessageWithoutTimeoutStays();
    void screenshotStatusMessageWhenRequested();

private:
    QTemporaryDir m_dir;
};

void TstMainWindow::initTestCase()
{
    QVERIFY(m_dir.isValid());
    qputenv("XDG_RUNTIME_DIR", m_dir.path().toUtf8());
    qputenv("BELKA_DATA_DIR", m_dir.path().toUtf8());
    qputenv("BELKA_BACKEND", QByteArray("herdr"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TstMainWindow::init()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.clear();
}

void TstMainWindow::statusMessageIsClearedAfterTimeout()
{
    app::MainWindow window;
    QLabel* message = window.findChild<QLabel*>(QStringLiteral("statusMessage"));
    QVERIFY(message);

    window.showStatus(QStringLiteral("mensagem curta"), 50);
    QCOMPARE(message->text(), QStringLiteral("mensagem curta"));
    QTRY_COMPARE_WITH_TIMEOUT(message->text(), QString(), 2000);
}

void TstMainWindow::statusMessageWithoutTimeoutStays()
{
    app::MainWindow window;
    QLabel* message = window.findChild<QLabel*>(QStringLiteral("statusMessage"));
    QVERIFY(message);

    window.showStatus(QStringLiteral("fica"));
    window.showStatus(QStringLiteral("troca"), 30);
    QTest::qWait(100);
    QCOMPARE(message->text(), QString());
    window.showStatus(QStringLiteral("sem prazo"));
    QTest::qWait(60);
    QCOMPARE(message->text(), QStringLiteral("sem prazo"));
}

void TstMainWindow::screenshotStatusMessageWhenRequested()
{
    const QString dir = qEnvironmentVariable("BELKA_SCREENSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("BELKA_SCREENSHOT_DIR não definido");

    app::MainWindow window;
    window.resize(1280, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.showStatus(QStringLiteral("belka: não foi possível iniciar o belka-server"));
    QTest::qWait(50);
    QVERIFY(window.statusBar()->grab().save(QStringLiteral("%1/81-barra-status-mensagem.png").arg(dir)));
}

QTEST_MAIN(TstMainWindow)
#include "tst_mainwindow.moc"
