#include "EditStore.h"
#include "SpotModel.h"

#include <QTemporaryDir>
#include <QtTest>

class SpotModelTest : public QObject {
    Q_OBJECT
private slots:
    void spots_round_trip()
    {
        QVariantList spots{makeSpot(QStringLiteral("s1"), 0.25, 0.4, 0.01)};
        spots = withSpotUpdated(spots, QStringLiteral("s1"),
            {{"x", 0.3}, {"mode", "repair"}, {"source_dx", 0.05}, {"source_dy", -0.02},
             {"feather", 0.7}, {"opacity", 0.8}, {"commit", true}});
        const QVariantMap spot = spots.first().toMap();
        QCOMPARE(spot.value("x").toDouble(), 0.3);
        QCOMPARE(spot.value("y").toDouble(), 0.4);
        QCOMPARE(spot.value("mode").toString(), QString("repair"));
        QVERIFY(!spot.contains("commit"));   // view-only flags are not stored

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EditStore store(dir.filePath("catalog.sqlite"));
        QVERIFY(store.isOpen());
        EditRecord record;
        record.stock = "portra_400";
        record.controls.insert("spots", spots);
        QVERIFY(store.save(dir.filePath("a.tif"), record, true));
        const auto loaded = store.load(dir.filePath("a.tif"));
        QVERIFY(loaded.has_value());
        const QVariantMap back = loaded->controls.value("spots").toList().first().toMap();
        for (const QString& key : {"id", "origin", "x", "y", "radius", "mode", "source_dx", "source_dy", "feather", "opacity"})
            QVERIFY2(back.value(key) == spot.value(key) || qFuzzyCompare(back.value(key).toDouble(), spot.value(key).toDouble()),
                     qPrintable(key));
    }

    // A brushed stroke: anchored at its first point, the path stored as offsets in
    // fractions of the long edge, dense points thinned, and parsed for the engine.
    void stroke_is_built_and_parsed()
    {
        const int w = 6000, h = 4000;
        QVariantList points;
        for (int i = 0; i <= 100; ++i)       // 100 px along x, a point every pixel
            points.append(QVariantMap{{"x", (1000.0 + i) / w}, {"y", 2000.0 / h}});
        const QVariantMap stroke = makeStroke(QStringLiteral("b1"), points, 6.0 / w, w, h);
        QCOMPARE(stroke.value("x").toDouble(), 1000.0 / w);
        const QVariantList path = stroke.value("path").toList();
        QVERIFY2(path.size() % 2 == 0 && path.size() >= 4, "path is a flat list of offset pairs");
        QVERIFY2(path.size() / 2 <= 60, qPrintable(QString("dense points are thinned (%1)").arg(path.size() / 2)));
        QCOMPARE(path.at(0).toDouble(), 0.0);
        QVERIFY(qAbs(path.at(path.size() - 2).toDouble() - 100.0 / w) < 1e-9);   // the end point is kept
        const auto engine = engineSpots({stroke});
        QCOMPARE(engine.front().path.size(), static_cast<std::size_t>(path.size() / 2));
        QVERIFY(qAbs(engine.front().path.back().x - 100.0F / w) < 1e-6F);
        // A path survives updates and is clamped like the offsets.
        const QVariantList moved = withSpotUpdated({stroke}, "b1", {{"x", 0.5}, {"path", QVariantList{0.0, 0.0, 3.0, 0.0}}});
        const QVariantList clamped = moved.first().toMap().value("path").toList();
        QCOMPARE(clamped.at(2).toDouble(), 1.0);
    }

    // Dust the engine found comes back as a stored spot under the id we give it.
    void engine_spot_becomes_stored()
    {
        dfee::Spot s;
        s.origin = "detected";
        s.x = 0.25F; s.y = 0.5F; s.radius = 0.004F;
        s.source_dx = 0.01F; s.source_dy = -0.02F;
        const QVariantMap m = storedSpot(s, QStringLiteral("d1"));
        QCOMPARE(m.value("id").toString(), QString("d1"));
        QCOMPARE(m.value("origin").toString(), QString("detected"));
        QCOMPARE(m.value("mode").toString(), QString("auto"));
        QVERIFY(qAbs(m.value("source_dy").toDouble() + 0.02) < 1e-6);
        QVERIFY(!m.contains("path"));
        const auto back = engineSpots({m});
        QCOMPARE(back.front().x, 0.25F);
        QCOMPARE(back.front().origin, std::string("detected"));
    }

    void spots_are_per_photo()
    {
        QVERIFY(isPerPhotoKey("spots"));
        QVERIFY(isPerPhotoKey("crop_x"));
        QVERIFY(isPerPhotoKey("straighten_deg"));
        QVERIFY(!isPerPhotoKey("exposure"));
        const QVariantMap photoA{{"exposure", 0.5}, {"spots", QVariantList{makeSpot("s1", 0.5, 0.5, 0.01)}}};
        const QVariantMap look = withoutPerPhotoKeys(photoA);           // Copy look / save preset
        QVERIFY(!look.contains("spots"));
        QVERIFY(look.contains("exposure"));
        QVariantMap photoB{{"exposure", 0.0}, {"spots", QVariantList{}}};
        const QVariantMap pasted = withLookApplied(photoB, photoA);      // Paste look / apply preset
        QCOMPARE(pasted.value("exposure").toDouble(), 0.5);
        QVERIFY(pasted.value("spots").toList().isEmpty());
        QVariantMap photoC{{"spots", QVariantList{makeSpot("c1", 0.2, 0.2, 0.02)}}};
        QCOMPARE(withLookApplied(photoC, {{"spots", QVariantList{}}}).value("spots").toList().size(), 1);
    }

    void sync_spots_replaces()
    {
        const QVariantList source{makeSpot("s1", 0.1, 0.1, 0.01), makeSpot("s2", 0.9, 0.9, 0.02)};
        int counter = 0;
        const QVariantList synced = withFreshIds(source, [&counter] { return QStringLiteral("n%1").arg(++counter); });
        QCOMPARE(synced.size(), 2);
        QCOMPARE(synced.at(0).toMap().value("id").toString(), QString("n1"));
        QCOMPARE(synced.at(1).toMap().value("id").toString(), QString("n2"));
        QCOMPARE(synced.at(1).toMap().value("radius").toDouble(), 0.02);
    }

    void spots_request_serialises()
    {
        QVariantList spots{makeSpot("s1", 0.25, 0.4, 0.01)};
        spots = withSpotUpdated(spots, "s1", {{"mode", "clone"}, {"source_dx", 0.05}});
        const std::vector<dfee::Spot> engine = engineSpots(spots);
        QCOMPARE(int(engine.size()), 1);
        QCOMPARE(QString::fromStdString(engine[0].id), QString("s1"));
        QCOMPARE(engine[0].x, 0.25F);
        QCOMPARE(engine[0].radius, 0.01F);
        QVERIFY(engine[0].mode == dfee::SpotMode::Clone);
        QCOMPARE(engine[0].source_dx, 0.05F);
        QCOMPARE(engine[0].feather, 0.5F);
        QCOMPARE(engine[0].opacity, 1.0F);
        // Unknown modes fall back to Auto rather than dropping the spot.
        spots = withSpotUpdated(spots, "s1", {{"mode", "bogus"}});
        QVERIFY(engineSpots(spots)[0].mode == dfee::SpotMode::Auto);
    }

    void view_mapping_round_trips()
    {
        const QVariantMap controls{{"crop_x", 0.1}, {"crop_y", 0.05}, {"crop_w", 0.7}, {"crop_h", 0.8},
                                   {"straighten_deg", -6.0}, {"rotate_quadrant", 1}, {"flip_h", true}};
        for (const QPointF p : {QPointF(0.5, 0.5), QPointF(0.31, 0.62), QPointF(0.7, 0.2)}) {
            const QPointF view = sourceToView(controls, 6000, 4000, p);
            const QPointF back = viewToSource(controls, 6000, 4000, view);
            QVERIFY2(qAbs(back.x() - p.x()) < 1e-4 && qAbs(back.y() - p.y()) < 1e-4,
                     qPrintable(QString("%1,%2 -> %3,%4").arg(p.x()).arg(p.y()).arg(back.x()).arg(back.y())));
        }
        // Identity geometry maps a point to itself and a radius to its share of the width.
        QCOMPARE(sourceToView({}, 6000, 4000, QPointF(0.25, 0.75)), QPointF(0.25, 0.75));
        QVERIFY(qAbs(sourceLongEdgeToViewWidth({}, 6000, 4000, 0.01) - 0.01) < 1e-9);
        // A half-width crop doubles a radius's share of the view width.
        QVERIFY(qAbs(sourceLongEdgeToViewWidth({{"crop_w", 0.5}}, 6000, 4000, 0.01) - 0.02) < 1e-6);
    }
};

QTEST_GUILESS_MAIN(SpotModelTest)
#include "spot_model_test.moc"
