#include "app/mainwindow.h"
#include "app/settingsdialog.h"
#include "backend/agentbackend.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace app = belka::app;
namespace backend = belka::backend;

class TstSettingsDialog : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void defaultBackendIsHerdr();
    void storedChoiceIsSavedAndRead();
    void invalidStoredValueFallsBackToHerdr();
    void environmentOverridesStoredChoice();
    void invalidEnvironmentValueIsIgnored();
    void factoryBuildsBackendForKind();

private:
    QTemporaryDir m_dir;
};

void TstSettingsDialog::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TstSettingsDialog::init()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.clear();
    qputenv("BELKA_BACKEND", QByteArray());
}

void TstSettingsDialog::defaultBackendIsHerdr()
{
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("herdr"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("herdr"));
}

void TstSettingsDialog::storedChoiceIsSavedAndRead()
{
    app::settings::setStoredBackendKind(QStringLiteral("belka"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));

    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(raw.value(QStringLiteral("backend/kind")).toString(), QStringLiteral("belka"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));
}

void TstSettingsDialog::invalidStoredValueFallsBackToHerdr()
{
    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    raw.setValue(QStringLiteral("backend/kind"), QStringLiteral("xyz"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("herdr"));
}

void TstSettingsDialog::environmentOverridesStoredChoice()
{
    app::settings::setStoredBackendKind(QStringLiteral("herdr"));
    qputenv("BELKA_BACKEND", "belka");
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));

    std::unique_ptr<backend::AgentBackend> belka(app::createBackend(app::settings::backendKind(), nullptr));
    QCOMPARE(belka->name(), QStringLiteral("belka"));
    QVERIFY(!belka->isConnected());
}

void TstSettingsDialog::invalidEnvironmentValueIsIgnored()
{
    app::settings::setStoredBackendKind(QStringLiteral("belka"));
    qputenv("BELKA_BACKEND", "outro");
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));
}

void TstSettingsDialog::factoryBuildsBackendForKind()
{
    std::unique_ptr<backend::AgentBackend> herdr(app::createBackend(QStringLiteral("herdr"), nullptr));
    QCOMPARE(herdr->name(), QStringLiteral("herdr"));
    std::unique_ptr<backend::AgentBackend> belka(app::createBackend(QStringLiteral("belka"), nullptr));
    QCOMPARE(belka->name(), QStringLiteral("belka"));
}

QTEST_GUILESS_MAIN(TstSettingsDialog)
#include "tst_settingsdialog.moc"
