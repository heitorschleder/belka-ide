#include "app/island.h"
#include "theme/theme.h"

#include <QImage>
#include <QTest>
#include <QWidget>

using belka::app::Island;

class tst_Island : public QObject {
    Q_OBJECT

private slots:
    void cornersShowChromeAndCenterShowsIsland();
    void contentIsReachableAndResizes();
};

void tst_Island::cornersShowChromeAndCenterShowsIsland()
{
    auto* content = new QWidget;
    content->setAutoFillBackground(true);
    QPalette pal = content->palette();
    pal.setColor(QPalette::Window, belka::theme::island);
    content->setPalette(pal);

    Island island(content);
    island.resize(200, 100);
    const QImage image = island.grab().toImage();

    QCOMPARE(image.pixelColor(0, 0), belka::theme::chrome);
    QVERIFY(image.pixelColor(100, 50) != belka::theme::chrome);
    QCOMPARE(image.pixelColor(100, 50), belka::theme::island);
}

void tst_Island::contentIsReachableAndResizes()
{
    auto* content = new QWidget;
    Island island(content);
    island.resize(300, 150);
    island.show();

    QCOMPARE(island.content(), content);
    QTRY_COMPARE(content->size(), QSize(300, 150));
}

QTEST_MAIN(tst_Island)
#include "tst_island.moc"
