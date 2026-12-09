#include "ScanControls.h"

#include <QtTest>

class ScanControlsTest : public QObject {
    Q_OBJECT
private slots:
    void defaultsAreNeutral()
    {
        const QVariantMap d = scanControlDefaults();
        QCOMPARE(d.value("scan_auto").toBool(), true);
        QCOMPARE(d.value("scan_fade_color").toString(), QString("stock"));
        for (const char* key : {"scan_punch", "scan_highlights", "scan_shadows", "scan_fade", "scan_color",
                                "scan_palette", "scan_balance_warmth", "scan_balance_tint", "scan_black", "scan_white"})
            QCOMPARE(d.value(key).toDouble(), 0.0);
        QCOMPARE(d.size(), 12);
    }

    void storedWithoutScanAutoIsOff()
    {
        QVariantMap merged{{"scan_auto", true}};
        migrateStoredScan(merged, QVariantMap{{"contrast", 10}});   // an edit saved before Develop & Scan
        QCOMPARE(merged.value("scan_auto").toBool(), false);
        QVariantMap kept{{"scan_auto", true}};
        migrateStoredScan(kept, QVariantMap{{"scan_auto", true}});
        QCOMPARE(kept.value("scan_auto").toBool(), true);
    }

    void scanAutoAlwaysStored()
    {
        QVERIFY(scanKeyAlwaysStored("scan_auto"));
        QVERIFY(!scanKeyAlwaysStored("scan_punch"));
    }

    void rangesAndLabels()
    {
        const auto ranges = scanControlRanges();
        QCOMPARE(ranges.value("scan_fade"), qMakePair(0.0, 100.0));
        QCOMPARE(ranges.value("scan_punch"), qMakePair(-100.0, 100.0));
        QCOMPARE(ranges.size(), 10);
        QCOMPARE(ranges.value("scan_black"), qMakePair(-100.0, 100.0));
        QCOMPARE(scanControlLabels().value("scan_white"), QString("White point"));
        QCOMPARE(scanControlLabels().value("scan_highlights"), QString("Scan highlights"));
        QCOMPARE(scanControlLabels().value("scan_auto"), QString("Auto scan"));
        QVERIFY(isScanFadeColor("warm") && !isScanFadeColor("sepia"));
    }
};

QTEST_GUILESS_MAIN(ScanControlsTest)
#include "scan_controls_test.moc"
