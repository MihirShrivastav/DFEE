#include "PrintControls.h"

#include <QtTest>

class PrintControlsTest : public QObject {
    Q_OBJECT
private:
    static QHash<QString, PrintStockInfo> stubStocks()
    {
        return {{"kodak_2383", PrintStockInfo{"print_density_v1", 1.0, 2.0, 3.0, 4.0}},
                {"fuji_3510", PrintStockInfo{"print_v2", 0.0, 0.0, 0.0, 0.0}}};
    }

private slots:
    void timingDefaultsAndRanges()
    {
        const QVariantMap d = printTimingDefaults();
        QCOMPARE(d.value("print_auto_timing").toBool(), false);
        for (const char* key : {"print_density", "print_light_c", "print_light_m", "print_light_y"})
            QCOMPARE(d.value(key).toDouble(), 0.0);
        QCOMPARE(printTimingRanges().value("print_density"), qMakePair(-24.0, 24.0));
        QCOMPARE(printTimingRanges().value("print_light_m"), qMakePair(-12.0, 12.0));
    }

    void printStockAppliesDefaultTiming()
    {
        const auto stocks = stubStocks();
        QVariantMap controls = printTimingDefaults();
        controls.insert("print_stock", "none");
        controls.insert("print_c", 7.0);
        applyPrintStock(controls, "kodak_2383", stocks);
        QCOMPARE(controls.value("print_stock").toString(), QString("kodak_2383"));
        QCOMPARE(controls.value("print_density").toDouble(), 1.0);
        QCOMPARE(controls.value("print_light_c").toDouble(), 2.0);
        QCOMPARE(controls.value("print_light_m").toDouble(), 3.0);
        QCOMPARE(controls.value("print_light_y").toDouble(), 4.0);
        controls.insert("print_light_c", -5.0);          // the user's own timing
        applyPrintStock(controls, "fuji_3510", stocks);  // a print_v2 stock leaves its own keys alone
        QCOMPARE(controls.value("print_stock").toString(), QString("fuji_3510"));
        QCOMPARE(controls.value("print_c").toDouble(), 7.0);
        applyPrintStock(controls, "kodak_2383", stocks); // choosing 2383 again restores its timing
        QCOMPARE(controls.value("print_light_c").toDouble(), 2.0);
        const QVariantMap neutral = printTimingNeutral("kodak_2383", stocks);
        QCOMPARE(neutral.value("print_light_y").toDouble(), 4.0);
        QCOMPARE(printTimingNeutral("fuji_3510", stocks).value("print_light_y").toDouble(), 0.0);
    }

    void printDisabledForSlide()
    {
        QVERIFY(!printAllowedFor("velvia_50", "slide"));
        QVERIFY(!printAllowedFor("hp5_plus", "bw"));
        QVERIFY(!printAllowedFor("none", "negative"));
        QVERIFY(printAllowedFor("vision3_250d", "negative"));
    }

    void migratesEditorialMatte()
    {
        QVariantMap merged{{"print_stock", "editorial_matte"}, {"paper_finish", "none"}};
        migrateStoredPrint(merged);
        QCOMPARE(merged.value("print_stock").toString(), QString("none"));
        QCOMPARE(merged.value("paper_finish").toString(), QString("matte"));

        QVariantMap other{{"print_stock", "kodak_2383"}, {"paper_finish", "none"}};
        migrateStoredPrint(other);
        QCOMPARE(other.value("print_stock").toString(), QString("kodak_2383"));
        QCOMPARE(other.value("paper_finish").toString(), QString("none"));
    }
};

QTEST_GUILESS_MAIN(PrintControlsTest)
#include "print_controls_test.moc"
