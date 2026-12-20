#include "StockCatalog.h"

#include <QDir>
#include <QtTest>

class StockCatalogTest : public QObject {
    Q_OBJECT
private slots:
    // Every engine stock profile must have a catalog entry (a new YAML without one
    // would appear in the Films browser with no group, ISO or description).
    void coversEveryStockProfile()
    {
        const QString root = QStringLiteral(DFEE_REPO_ROOT);
        const auto catalog = loadStockCatalog(root + "/desktop/resources/stocks/catalog.json");
        const QStringList yamls = QDir(root + "/profiles/stocks").entryList({"*.yaml"}, QDir::Files);
        QVERIFY(yamls.size() >= 33);
        for (const QString& f : yamls) {
            const QString id = f.chopped(5);
            QVERIFY2(catalog.contains(id), qPrintable("missing catalog entry: " + id));
            const StockInfo info = catalog.value(id);
            QVERIFY2(QStringList({"negative", "slide", "bw"}).contains(info.group), qPrintable(id));
            QVERIFY2(info.iso > 0, qPrintable(id));
            QVERIFY2(!info.blurb.isEmpty() && info.blurb.size() <= 60, qPrintable(id));
        }
    }

    void missingFileGivesEmptyCatalog()
    {
        QVERIFY(loadStockCatalog("Z:/no/such/catalog.json").isEmpty());
    }

    void upgradedStockLabels()
    {
        const auto catalog = loadStockCatalog(QStringLiteral(DFEE_REPO_ROOT) + "/desktop/resources/stocks/catalog.json");
        QVERIFY(catalog.value("kodachrome_64").upgraded);
        QVERIFY(catalog.value("superia_400").upgraded);
        QVERIFY(catalog.value("cinestill_800t").upgraded);
        QVERIFY(catalog.value("gold_200").upgraded);
        QVERIFY(catalog.value("portra_800").upgraded);
        QVERIFY(catalog.value("portra_160").upgraded);
        QVERIFY(catalog.value("ultramax_400").upgraded);
        QVERIFY(catalog.value("vision3_250d").upgraded);
        QVERIFY(catalog.value("portra_400").upgraded);
        QVERIFY(catalog.value("tri_x_400").upgraded);
        QVERIFY(catalog.value("tmax_100").upgraded);
        QVERIFY(catalog.value("hp5_plus").upgraded);
        QVERIFY(!catalog.value("delta_100").upgraded);
        QVERIFY(catalog.value("colorplus_200").upgraded);
        QVERIFY(catalog.value("ektar_100").upgraded);
        QVERIFY(catalog.value("pro_400h").upgraded);
        QVERIFY(catalog.value("vision3_500t").upgraded);
        QVERIFY(catalog.value("fuji_eterna_250d").upgraded);
        QVERIFY(catalog.value("cinestill_400d").upgraded);
        QVERIFY(catalog.value("kodachrome_25").upgraded);
        QVERIFY(catalog.value("velvia_50").upgraded);
        QVERIFY(catalog.value("velvia_100").upgraded);
        QVERIFY(catalog.value("provia_100f").upgraded);
        QVERIFY(catalog.value("astia_100").upgraded);
        QVERIFY(catalog.value("ektachrome_100").upgraded);
    }

    void groupLabels()
    {
        QCOMPARE(stockGroupLabel("negative"), QString("Color negative"));
        QCOMPARE(stockGroupLabel("slide"), QString("Slide"));
        QCOMPARE(stockGroupLabel("bw"), QString("B&W"));
    }
};

QTEST_GUILESS_MAIN(StockCatalogTest)
#include "stock_catalog_test.moc"
