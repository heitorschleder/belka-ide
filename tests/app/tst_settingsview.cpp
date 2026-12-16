#include "app/island.h"
#include "app/mainwindow.h"
#include "app/mcpsetup.h"
#include "app/settingsview.h"
#include "backend/agentbackend.h"

#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSignalSpy>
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

    void setConnectedSilently(bool connected) { m_connected = connected; }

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

QLabel* labelWithText(QWidget* parent, const QString& text)
{
    for (QLabel* label : parent->findChildren<QLabel*>()) {
        if (label->text() == text) {
            return label;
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

class TstSettingsView : public QObject {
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
    void escapeRequestsBack();
    void showReloadsServerStatus();
    void showSectionSelectsRow();
    void usesTwoIslands();
    void rightTitleFollowsSection();
    void narrowWindowUsesOneColumn();
    void wideWindowUsesTwoColumns();
    void loneCardSpansFullWidth();
    void commandBlockDoesNotWrap();
    void screenshotsWhenRequested();

private:
    QTemporaryDir m_dir;
};

void TstSettingsView::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TstSettingsView::init()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.clear();
    qputenv("BELKA_BACKEND", QByteArray());
}

void TstSettingsView::defaultBackendIsBelka()
{
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));
}

void TstSettingsView::storedChoiceIsSavedAndRead()
{
    app::settings::setStoredBackendKind(QStringLiteral("belka"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));

    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(raw.value(QStringLiteral("backend/kind")).toString(), QStringLiteral("belka"));
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));

    app::settings::setStoredBackendKind(QStringLiteral("herdr"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("herdr"));
}

void TstSettingsView::invalidStoredValueFallsBackToBelka()
{
    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    raw.setValue(QStringLiteral("backend/kind"), QStringLiteral("xyz"));
    QCOMPARE(app::settings::storedBackendKind(), QStringLiteral("belka"));
}

void TstSettingsView::environmentOverridesStoredChoice()
{
    app::settings::setStoredBackendKind(QStringLiteral("herdr"));
    qputenv("BELKA_BACKEND", "belka");
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));

    std::unique_ptr<backend::AgentBackend> belka(app::createBackend(app::settings::backendKind(), nullptr));
    QCOMPARE(belka->name(), QStringLiteral("belka"));
    QVERIFY(!belka->isConnected());
}

void TstSettingsView::invalidEnvironmentValueIsIgnored()
{
    app::settings::setStoredBackendKind(QStringLiteral("belka"));
    qputenv("BELKA_BACKEND", "outro");
    QCOMPARE(app::settings::backendKind(), QStringLiteral("belka"));
}

void TstSettingsView::factoryBuildsBackendForKind()
{
    std::unique_ptr<backend::AgentBackend> herdr(app::createBackend(QStringLiteral("herdr"), nullptr));
    QCOMPARE(herdr->name(), QStringLiteral("herdr"));
    std::unique_ptr<backend::AgentBackend> belka(app::createBackend(QStringLiteral("belka"), nullptr));
    QCOMPARE(belka->name(), QStringLiteral("belka"));
}

void TstSettingsView::splashBoxIsOnByDefaultAndStoresChoice()
{
    app::SettingsView dialog(nullptr);
    QCheckBox* box = checkBoxWithText(&dialog, kSplashText);
    QVERIFY(box);
    QVERIFY(box->isChecked());

    box->setChecked(false);
    QSettings raw(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    QCOMPARE(raw.value(QStringLiteral("appearance/splash")).toBool(), false);

    box->setChecked(true);
    QCOMPARE(raw.value(QStringLiteral("appearance/splash")).toBool(), true);
}

void TstSettingsView::importButtonAppearsOnlyWithBelkaBackend()
{
    app::SettingsView withoutBackend(nullptr);
    QPushButton* absent = buttonWithText(&withoutBackend, kImportText);
    QVERIFY(absent);
    QVERIFY(absent->isHidden());

    FakeBelkaBackend belka;
    app::SettingsView withBackend(&belka, nullptr);
    QPushButton* shown = buttonWithText(&withBackend, kImportText);
    QVERIFY(shown);
    QVERIFY(!shown->isHidden());
}

void TstSettingsView::importButtonFollowsBackendConnection()
{
    FakeBelkaBackend belka;
    app::SettingsView dialog(&belka, nullptr);
    QPushButton* button = buttonWithText(&dialog, kImportText);
    QVERIFY(button);
    QVERIFY(!button->isEnabled());

    belka.setConnected(true);
    QVERIFY(button->isEnabled());

    belka.setConnected(false);
    QVERIFY(!button->isEnabled());
}

void TstSettingsView::sectionsListShowsThreeSections()
{
    app::SettingsView dialog(nullptr);
    QListWidget* sections = dialog.findChild<QListWidget*>();
    QVERIFY(sections);
    QCOMPARE(sections->count(), 3);
    QCOMPARE(sections->item(0)->text(), QStringLiteral("Aparência"));
    QCOMPARE(sections->item(1)->text(), QStringLiteral("Servidor de terminais"));
    QCOMPARE(sections->item(2)->text(), QStringLiteral("Agentes e MCP"));
}

void TstSettingsView::lastSectionIsRemembered()
{
    {
        app::SettingsView dialog(nullptr);
        dialog.findChild<QListWidget*>()->setCurrentRow(2);
    }
    app::SettingsView reopened(nullptr);
    QCOMPARE(reopened.findChild<QListWidget*>()->currentRow(), 2);
}

void TstSettingsView::escapeRequestsBack()
{
    app::SettingsView view(nullptr);
    view.resize(900, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowActive(&view));

    QSignalSpy back(&view, &app::SettingsView::backRequested);
    QTest::keyClick(&view, Qt::Key_Escape);
    QCOMPARE(back.count(), 1);
}

void TstSettingsView::showReloadsServerStatus()
{
    FakeBelkaBackend belka;
    app::SettingsView view(&belka, nullptr);
    QLabel* status = labelWithText(&view, QStringLiteral("Servidor da Belka: desconectado"));
    QVERIFY(status);

    belka.setConnectedSilently(true);
    view.show();
    QCOMPARE(status->text(), QStringLiteral("Servidor da Belka: conectado"));
}

void TstSettingsView::showSectionSelectsRow()
{
    app::SettingsView view(nullptr);
    view.showSection(1);
    QCOMPARE(view.findChild<QListWidget*>()->currentRow(), 1);
    view.showSection(99);
    QCOMPARE(view.findChild<QListWidget*>()->currentRow(), 2);
}

void TstSettingsView::usesTwoIslands()
{
    app::SettingsView view(nullptr);
    QCOMPARE(view.findChildren<app::Island*>().size(), 2);
}

void TstSettingsView::rightTitleFollowsSection()
{
    app::SettingsView view(nullptr);
    const auto rightTitle = [&view] {
        for (QLabel* label : view.findChildren<QLabel*>(QStringLiteral("islandTitle"))) {
            if (label->text() != QStringLiteral("Configurações"))
                return label->text();
        }
        return QString();
    };
    view.showSection(0);
    QCOMPARE(rightTitle(), QStringLiteral("Aparência"));
    view.showSection(1);
    QCOMPARE(rightTitle(), QStringLiteral("Servidor de terminais"));
    view.showSection(2);
    QCOMPARE(rightTitle(), QStringLiteral("Agentes e MCP"));
}

void TstSettingsView::narrowWindowUsesOneColumn()
{
    app::SettingsView view(nullptr);
    view.resize(1000, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.showSection(0);
    QTest::qWait(20);
    QWidget* fontCard = labelWithText(&view, QStringLiteral("Tamanho da fonte"))->parentWidget();
    QWidget* splashCard = checkBoxWithText(&view, kSplashText)->parentWidget();
    QCOMPARE(splashCard->x(), fontCard->x());
    QVERIFY(splashCard->y() > fontCard->y());

    view.showSection(2);
    QTest::qWait(20);
    QWidget* statusCard = labelWithText(&view, QStringLiteral("Servidor da Belka: desconectado"))->parentWidget();
    QWidget* hooksCard = labelWithText(&view, QStringLiteral("Hooks do Claude Code (opcional)"))->parentWidget();
    QCOMPARE(hooksCard->width(), statusCard->width());
}

void TstSettingsView::wideWindowUsesTwoColumns()
{
    app::SettingsView view(nullptr);
    view.resize(1600, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.showSection(0);
    QTest::qWait(20);
    QWidget* fontCard = labelWithText(&view, QStringLiteral("Tamanho da fonte"))->parentWidget();
    QWidget* splashCard = checkBoxWithText(&view, kSplashText)->parentWidget();
    QCOMPARE(splashCard->y(), fontCard->y());
    QVERIFY(splashCard->x() > fontCard->x());

    view.showSection(2);
    QTest::qWait(20);
    QWidget* statusCard = labelWithText(&view, QStringLiteral("Servidor da Belka: desconectado"))->parentWidget();
    QWidget* hooksCard = labelWithText(&view, QStringLiteral("Hooks do Claude Code (opcional)"))->parentWidget();
    QCOMPARE(hooksCard->width(), statusCard->width());
    QVERIFY(statusCard->width() > view.width() / 2);
}

void TstSettingsView::loneCardSpansFullWidth()
{
    app::SettingsView view(nullptr);
    view.resize(1600, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.showSection(1);
    QTest::qWait(20);
    QWidget* serverCard = labelWithText(&view, QStringLiteral("Vale ao reabrir a Belka."))->parentWidget();
    QVERIFY(serverCard->width() > view.width() / 2);
}

void TstSettingsView::commandBlockDoesNotWrap()
{
    app::SettingsView view(nullptr);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.showSection(2);
    QTest::qWait(20);

    const QString command = app::mcp::claudeAddCommandText(app::mcp::launcher());
    QPlainTextEdit* box = nullptr;
    for (QPlainTextEdit* edit : view.findChildren<QPlainTextEdit*>()) {
        if (edit->toPlainText() == command)
            box = edit;
    }
    QVERIFY(box);
    QCOMPARE(box->lineWrapMode(), QPlainTextEdit::NoWrap);
    QCOMPARE(box->document()->blockCount(), 1);
    QCOMPARE(box->verticalScrollBar()->maximum(), 0);
}

void TstSettingsView::screenshotsWhenRequested()
{
    const QString dir = qEnvironmentVariable("BELKA_SCREENSHOT_DIR");
    if (dir.isEmpty())
        QSKIP("BELKA_SCREENSHOT_DIR não definido");

    FakeBelkaBackend belka;
    app::SettingsView view(&belka, nullptr);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const QStringList names{QStringLiteral("aparencia"), QStringLiteral("servidor"), QStringLiteral("agentes-mcp")};
    for (int row = 0; row < names.size(); ++row) {
        view.showSection(row);
        QTest::qWait(50);
        QVERIFY(view.grab().save(QStringLiteral("%1/83-secao-%2.png").arg(dir, names.at(row))));
    }
}

QTEST_MAIN(TstSettingsView)
#include "tst_settingsview.moc"
