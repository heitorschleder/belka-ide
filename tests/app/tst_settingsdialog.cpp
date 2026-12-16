#include "app/mainwindow.h"
#include "app/settingsdialog.h"
#include "backend/agentbackend.h"

#include <QCheckBox>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace app = belka::app;
namespace backend = belka::backend;

namespace {

class FakeBelkaBackend : public backend::AgentBackend {
public:
    using backend::AgentBackend::AgentBackend;

    QString name() const override { return QStringLiteral("belka"); }
    void start() override {}
    bool isConnected() const override { return m_connected; }
    const belka::herdr::Snapshot& snapshot() const override { return m_snapshot; }
    QStringList attachCommand(const QString&) const override { return {}; }

    void createSpace(const QString&, const QString&, backend::Done done) override { done(false, {}, {}); }
    void renameSpace(const QString&, const QString&, backend::Done done) override { done(false, {}, {}); }
    void createTerminal(const QString&, const QString&, const QString&, const QString&, backend::Done done) override
    {
        done(false, {}, {});
    }
    void renameTerminal(const QString&, const QString&, backend::Done done) override { done(false, {}, {}); }
    void prompt(const QString&, const QString&, backend::Done done) override { done(false, {}, {}); }

    void setConnected(bool connected)
    {
        m_connected = connected;
        emit connectedChanged(connected);
    }

private:
    bool m_connected = false;
    belka::herdr::Snapshot m_snapshot;
};

QPushButton* buttonWithText(QWidget* parent, const QString& text)
{
    for (QPushButton* button : parent->findChildren<QPushButton*>()) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
}

QCheckBox* checkBoxWithText(QWidget* parent, const QString& text)
{
    for (QCheckBox* box : parent->findChildren<QCheckBox*>()) {
        if (box->text() == text) {
            return box;
        }
    }
    return nullptr;
}

const QString kImportText = QStringLiteral("Importar do herdr…");
const QString kSplashText = QStringLiteral("Mostrar tela de abertura");

}

class TstSettingsDialog : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void defaultBackendIsBelka();
    void storedChoiceIsSavedAndRead();
    void invalidStoredValueFallsBackToBelka();
    void environmentOverridesStoredChoice();
    void invalidEnvironmentValueIsIgnored();
    void factoryBuildsBackendForKind();
    void splashBoxIsOnByDefaultAndStoresChoice();
    void importButtonAppearsOnlyWithBelkaBackend();
    void importButtonFollowsBackendConnection();
    void sectionsListShowsThreeSections();
    void lastSectionIsRemembered();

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

void TstSettingsDialog::defaultBackendIsBelka()
{
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));
}

void TstSettingsDialog::storedChoiceIsSavedAndRead()
{
    app::settings::setStoredBackendKind(QStringLiteral("belka"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));

    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(raw.value(QStringLiteral("backend/kind")).toString(), QStringLiteral("belka"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));

    app::settings::setStoredBackendKind(QStringLiteral("herdr"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("herdr"));
}

void TstSettingsDialog::invalidStoredValueFallsBackToBelka()
{
    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    raw.setValue(QStringLiteral("backend/kind"), QStringLiteral("xyz"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));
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

void TstSettingsDialog::splashBoxIsOnByDefaultAndStoresChoice()
{
    app::SettingsDialog dialog(nullptr);
    QCheckBox* box = checkBoxWithText(&dialog, kSplashText);
    QVERIFY(box);
    QVERIFY(box->isChecked());

    box->setChecked(false);
    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(raw.value(QStringLiteral("appearance/splash")).toBool(), false);

    box->setChecked(true);
    QCOMPARE(raw.value(QStringLiteral("appearance/splash")).toBool(), true);
}

void TstSettingsDialog::importButtonAppearsOnlyWithBelkaBackend()
{
    app::SettingsDialog withoutBackend(nullptr);
    QPushButton* absent = buttonWithText(&withoutBackend, kImportText);
    QVERIFY(absent);
    QVERIFY(absent->isHidden());

    FakeBelkaBackend belka;
    app::SettingsDialog withBackend(&belka, nullptr);
    QPushButton* shown = buttonWithText(&withBackend, kImportText);
    QVERIFY(shown);
    QVERIFY(!shown->isHidden());
}

void TstSettingsDialog::importButtonFollowsBackendConnection()
{
    FakeBelkaBackend belka;
    app::SettingsDialog dialog(&belka, nullptr);
    QPushButton* button = buttonWithText(&dialog, kImportText);
    QVERIFY(button);
    QVERIFY(!button->isEnabled());

    belka.setConnected(true);
    QVERIFY(button->isEnabled());

    belka.setConnected(false);
    QVERIFY(!button->isEnabled());
}

void TstSettingsDialog::sectionsListShowsThreeSections()
{
    app::SettingsDialog dialog(nullptr);
    QListWidget* sections = dialog.findChild<QListWidget*>();
    QVERIFY(sections);
    QCOMPARE(sections->count(), 3);
    QCOMPARE(sections->item(0)->text(), QStringLiteral("Aparência"));
    QCOMPARE(sections->item(1)->text(), QStringLiteral("Servidor de terminais"));
    QCOMPARE(sections->item(2)->text(), QStringLiteral("Agentes e MCP"));
}

void TstSettingsDialog::lastSectionIsRemembered()
{
    {
        app::SettingsDialog dialog(nullptr);
        dialog.findChild<QListWidget*>()->setCurrentRow(2);
    }
    app::SettingsDialog reopened(nullptr);
    QCOMPARE(reopened.findChild<QListWidget*>()->currentRow(), 2);
}

QTEST_MAIN(TstSettingsDialog)
#include "tst_settingsdialog.moc"
