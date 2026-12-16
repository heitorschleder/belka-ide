#include "app/mainwindow.h"

#include <QTest>

using belka::app::renameAgentArgs;
using belka::app::renameSpaceArgs;

class TstRename : public QObject {
    Q_OBJECT

private slots:
    void spaceArgs()
    {
        QCOMPARE(renameSpaceArgs(QStringLiteral("w13"), QStringLiteral("Backend")),
                 QStringList({QStringLiteral("workspace"), QStringLiteral("rename"), QStringLiteral("w13"),
                              QStringLiteral("Backend")}));
    }

    void agentArgs()
    {
        QCOMPARE(renameAgentArgs(QStringLiteral("w13:p2"), QStringLiteral("Revisor")),
                 QStringList({QStringLiteral("agent"), QStringLiteral("rename"), QStringLiteral("w13:p2"),
                              QStringLiteral("Revisor")}));
    }
};

QTEST_GUILESS_MAIN(TstRename)
#include "tst_rename.moc"
