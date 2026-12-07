#include "GrainControls.h"

#include <QtTest>

class GrainControlsTest : public QObject {
    Q_OBJECT
private slots:
    void defaultsFollowTheFilm()
    {
        const QVariantMap d = grainControlDefaults();
        QCOMPARE(d.value("grain_amount_rel").toDouble(), -1.0);
        QCOMPARE(d.value("grain_size_rel").toDouble(), -1.0);
        QCOMPARE(d.value("grain_character").toDouble(), -1.0);
    }

    void autoOffStartsAtTheFilm()
    {
        QVariantMap c{{"grain_auto", true}, {"grain_amount_rel", -1.0}, {"grain_size_rel", -1.0},
                      {"grain_character", -1.0}, {"grain_strength", 0.6}};
        setGrainAuto(c, false);
        QCOMPARE(c.value("grain_auto").toBool(), false);
        QCOMPARE(c.value("grain_amount_rel").toDouble(), 100.0);
        QCOMPARE(c.value("grain_size_rel").toDouble(), 100.0);
        QCOMPARE(c.value("grain_character").toDouble(), 50.0);
        QCOMPARE(c.value("grain_strength").toDouble(), -1.0);
        setGrainAuto(c, true);
        QCOMPARE(c.value("grain_auto").toBool(), true);
        QCOMPARE(c.value("grain_amount_rel").toDouble(), -1.0);
        QCOMPARE(c.value("grain_character").toDouble(), -1.0);
    }

    void movingASliderRetiresLegacyValues()
    {
        QVariantMap c{{"grain_auto", false}, {"grain_strength", 0.6}, {"grain_size", 0.5}, {"grain_roughness", 0.3},
                      {"grain_amount_rel", -1.0}};
        QVERIFY(setGrainRelative(c, "grain_amount_rel", 140.0));
        QCOMPARE(c.value("grain_amount_rel").toDouble(), 140.0);
        QCOMPARE(c.value("grain_strength").toDouble(), -1.0);
        QCOMPARE(c.value("grain_size").toDouble(), -1.0);
        QCOMPARE(c.value("grain_roughness").toDouble(), -1.0);
        QVERIFY(setGrainRelative(c, "grain_character", 500.0));
        QCOMPARE(c.value("grain_character").toDouble(), 100.0);   // clamped to its range
        QVERIFY(!setGrainRelative(c, "grain_strength", 1.0));     // not a relative key
    }

    void rangesAndLabels()
    {
        QCOMPARE(grainControlRanges().value("grain_amount_rel"), qMakePair(0.0, 200.0));
        QCOMPARE(grainControlRanges().value("grain_size_rel"), qMakePair(0.0, 200.0));
        QCOMPARE(grainControlRanges().value("grain_character"), qMakePair(0.0, 100.0));
        QCOMPARE(grainControlLabels().value("grain_amount_rel"), QString("Grain amount"));
    }
};

QTEST_GUILESS_MAIN(GrainControlsTest)
#include "grain_controls_test.moc"
