#include "app/dialogframe.h"
#include "app/namedialog.h"
#include "app/newagentdialog.h"
#include "app/spaceconfigdialog.h"

#include <QDir>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace belka::app;

class TstDialogFrame : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void contentDialogIsWideAsStandard();
    void nameDialogIsWideAsStandard();
    void nameDialogReturnsTrimmedName();
    void resizableDialogStartsAtStandardSize();
    void resizableDialogRemembersSize();

private:
    QTemporaryDir m_dir;
};

void TstDialogFrame::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TstDialogFrame::init()
{
    QSettings settings(QStringLiteral("belka"), QStringLiteral("belka-ide"));
    settings.clear();
}

void TstDialogFrame::contentDialogIsWideAsStandard()
{
    NewAgentDialog dialog(QDir::homePath());
    QCOMPARE(dialog.width(), kDialogWidth);
    QVERIFY(dialog.height() >= kDialogMinimumContentHeight);
}

void TstDialogFrame::nameDialogIsWideAsStandard()
{
    NameDialog dialog(QStringLiteral("Renomear space"), QStringLiteral("Atual"));
    QCOMPARE(dialog.width(), kDialogWidth);
    QVERIFY(dialog.height() >= kDialogMinimumContentHeight);
}

void TstDialogFrame::nameDialogReturnsTrimmedName()
{
    NameDialog dialog(QStringLiteral("Renomear agente"), QStringLiteral("  nome  "));
    QCOMPARE(dialog.name(), QStringLiteral("nome"));
}

void TstDialogFrame::resizableDialogStartsAtStandardSize()
{
    SpaceConfigDialog dialog(QDir::homePath(), {});
    QCOMPARE(dialog.width(), kDialogWidth);
    QCOMPARE(dialog.height(), kDialogHeight);
}

void TstDialogFrame::resizableDialogRemembersSize()
{
    {
        SpaceConfigDialog dialog(QDir::homePath(), {});
        dialog.resize(720, 520);
        dialog.done(QDialog::Rejected);
    }
    SpaceConfigDialog reopened(QDir::homePath(), {});
    QCOMPARE(reopened.width(), 720);
    QCOMPARE(reopened.height(), 520);
}

QTEST_MAIN(TstDialogFrame)
#include "tst_dialogframe.moc"
