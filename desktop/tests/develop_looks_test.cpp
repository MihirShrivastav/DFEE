#include "DevelopLooks.h"
#include "LegacyControls.h"

#include <QtTest>

class DevelopLooksTest : public QObject {
    Q_OBJECT
private slots:
    void test_look_table()
    {
        QCOMPARE(developLooks().size(), 5);
        const QStringList ids{"neutral", "lab_rich", "airy", "faded", "moody"};
        for (int i = 0; i < ids.size(); ++i) QCOMPARE(developLooks().at(i).id, ids.at(i));
        QCOMPARE(developLookKeys().size(), 8);
        QVERIFY(!developLookKeys().contains("film_exposure_ev"));
    }

    void test_apply_lab_rich()
    {
        const QVariantMap r = applyDevelopLook({}, "lab_rich");
        QCOMPARE(r.value("scan_punch").toDouble(), 25.0);
        QCOMPARE(r.value("scan_color").toDouble(), 20.0);
        QCOMPARE(r.value("scan_palette").toDouble(), -15.0);
        QCOMPARE(r.value("crossover").toDouble(), 100.0);
        QCOMPARE(r.value("scan_fade").toDouble(), 0.0);
        QCOMPARE(r.value("scan_fade_color").toString(), QString("stock"));
        QCOMPARE(r.value("film_exposure_ev").toDouble(), 0.0);
        QCOMPARE(matchDevelopLook(r), QString("lab_rich"));
    }

    void test_empty_matches_neutral() { QCOMPARE(matchDevelopLook({}), QString("neutral")); }

    void test_edit_makes_custom()
    {
        QVariantMap r = applyDevelopLook({}, "lab_rich");
        r.insert("scan_punch", 26.0);
        QCOMPARE(matchDevelopLook(r), QString("custom"));
        QVariantMap x = applyDevelopLook({}, "lab_rich");
        x.insert("crossover", 120.0);
        QCOMPARE(matchDevelopLook(x), QString("custom"));
    }

    void test_exposure_ignored_by_match()
    {
        QVariantMap r = applyDevelopLook({}, "lab_rich");
        r.insert("film_exposure_ev", 0.4);
        QCOMPARE(matchDevelopLook(r), QString("lab_rich"));
    }

    void test_look_exposure_offset()
    {
        const QVariantMap airy = applyDevelopLook({{"film_exposure_ev", 0.3}}, "airy");
        QVERIFY(qAbs(airy.value("film_exposure_ev").toDouble() - 1.6) < 1e-9);
        const QVariantMap back = applyDevelopLook(airy, "neutral");
        QVERIFY(qAbs(back.value("film_exposure_ev").toDouble() - 0.3) < 1e-9);
        const QVariantMap moody = applyDevelopLook({{"scan_punch", 7.0}, {"film_exposure_ev", 1.0}}, "moody");
        QVERIFY(qAbs(moody.value("film_exposure_ev").toDouble() - 0.3) < 1e-9);
    }

    void test_look_exposure_clamp()
    {
        QCOMPARE(applyDevelopLook({{"film_exposure_ev", 2.5}}, "airy").value("film_exposure_ev").toDouble(), 3.0);
    }

    void test_unknown_look()
    {
        const QVariantMap m{{"scan_punch", 12.0}, {"film_exposure_ev", 0.5}};
        QCOMPARE(applyDevelopLook(m, "nope"), m);
    }

    void test_legacy_keys()
    {
        const QStringList keys{"film_contrast", "highlight_rolloff", "shadow_lift", "film_color_density",
                               "emulsion_color_density", "highlight_color_hold", "shadow_color_retention",
                               "cg_crossbalance"};
        QCOMPARE(legacyControlKeys().mid(0, keys.size()), keys);
        QCOMPARE(legacyControlKeys().size(), keys.size() + 24);     // + the retired HSL mixer
        QVERIFY(legacyControlKeys().contains("hsl_red_h"));
        QVERIFY(legacyControlKeys().contains("hsl_magenta_l"));
        const QVariantMap d{{"film_contrast", 100.0}, {"highlight_rolloff", 100.0}, {"shadow_lift", 0.0},
                            {"film_color_density", 100.0}, {"emulsion_color_density", 0.0},
                            {"highlight_color_hold", 0.0}, {"shadow_color_retention", 0.0}};
        QVERIFY(!hasLegacyEdits(d, d));
        QVariantMap edited = d;
        edited.insert("film_contrast", 10.0);
        QVERIFY(hasLegacyEdits(edited, d));
        QVariantMap missing = d;
        missing.remove("shadow_lift");
        QVERIFY(!hasLegacyEdits(missing, d));
        QVariantMap hsl = d;
        hsl.insert("hsl_red_s", 20.0);
        QVERIFY(hasLegacyEdits(hsl, d));
        // A retired neutral cast inside film_character counts; mixer edits alone do not.
        QVariantMap mixer = d;
        mixer.insert("film_character", QVariantMap{{"palette", QVariantMap{{"red", QVariantMap{{"hue", 3.0}}}}}});
        QVERIFY(!hasLegacyEdits(mixer, d));
        QVariantMap cast = d;
        cast.insert("film_character", QVariantMap{{"crossover", QVariantMap{
            {"neutral", QVariantMap{{"shadow", QVariantMap{{"b", 0.01}}}}}}}});
        QVERIFY(hasNeutralCastEdit(cast));
        QVERIFY(hasLegacyEdits(cast, d));
    }
};

QTEST_GUILESS_MAIN(DevelopLooksTest)
#include "develop_looks_test.moc"
