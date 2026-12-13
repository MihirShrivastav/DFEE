#include "SpotModel.h"

#include "dfee/geometry_map.hpp"
#include "dfee/spots.hpp"

#include <algorithm>
#include <cmath>

namespace {

const QStringList& spotKeys()
{
    static const QStringList keys{"id", "origin", "x", "y", "radius", "mode",
                                  "source_dx", "source_dy", "feather", "opacity"};
    return keys;
}

QVariant clampedSpotValue(const QString& key, const QVariant& value)
{
    if (key == QLatin1String("id") || key == QLatin1String("origin") || key == QLatin1String("mode"))
        return value.toString();
    const double v = value.toDouble();
    if (key == QLatin1String("x") || key == QLatin1String("y")) return std::clamp(v, 0.0, 1.0);
    if (key == QLatin1String("radius")) return std::clamp(v, 0.0005, static_cast<double>(dfee::kMaxSpotRadius));
    if (key == QLatin1String("feather") || key == QLatin1String("opacity")) return std::clamp(v, 0.0, 1.0);
    return std::clamp(v, -1.0, 1.0);   // source offsets, as fractions of the long edge
}

}  // namespace

QVariantMap makeSpot(const QString& id, double x, double y, double radius)
{
    return {{"id", id}, {"origin", QStringLiteral("manual")},
            {"x", std::clamp(x, 0.0, 1.0)}, {"y", std::clamp(y, 0.0, 1.0)},
            {"radius", std::clamp(radius, 0.0005, static_cast<double>(dfee::kMaxSpotRadius))}, {"mode", QStringLiteral("auto")},
            {"source_dx", 0.0}, {"source_dy", 0.0}, {"feather", 0.5}, {"opacity", 1.0}};
}

QVariantList withSpotUpdated(QVariantList spots, const QString& id, const QVariantMap& fields)
{
    for (QVariant& entry : spots) {
        QVariantMap spot = entry.toMap();
        if (spot.value("id").toString() != id) continue;
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
            if (it.key() == QLatin1String("id") || !spotKeys().contains(it.key())) continue;
            spot.insert(it.key(), clampedSpotValue(it.key(), it.value()));
        }
        entry = spot;
        break;
    }
    return spots;
}

QVariantList withoutSpot(QVariantList spots, const QString& id)
{
    spots.removeIf([&id](const QVariant& v) { return v.toMap().value("id").toString() == id; });
    return spots;
}

QVariantList withFreshIds(QVariantList spots, const std::function<QString()>& newId)
{
    for (QVariant& entry : spots) {
        QVariantMap spot = entry.toMap();
        spot.insert("id", newId());
        entry = spot;
    }
    return spots;
}

std::vector<dfee::Spot> engineSpots(const QVariantList& spots)
{
    std::vector<dfee::Spot> out;
    out.reserve(static_cast<std::size_t>(spots.size()));
    for (const QVariant& entry : spots) {
        const QVariantMap m = entry.toMap();
        dfee::Spot s;
        s.id = m.value("id").toString().toStdString();
        s.origin = m.value("origin", QStringLiteral("manual")).toString().toStdString();
        s.x = static_cast<float>(m.value("x").toDouble());
        s.y = static_cast<float>(m.value("y").toDouble());
        s.radius = static_cast<float>(m.value("radius").toDouble());
        s.mode = dfee::parse_spot_mode(m.value("mode").toString().toStdString()).value_or(dfee::SpotMode::Auto);
        s.source_dx = static_cast<float>(m.value("source_dx").toDouble());
        s.source_dy = static_cast<float>(m.value("source_dy").toDouble());
        s.feather = static_cast<float>(m.value("feather", 0.5).toDouble());
        s.opacity = static_cast<float>(m.value("opacity", 1.0).toDouble());
        out.push_back(std::move(s));
    }
    return out;
}

bool isPerPhotoKey(const QString& key)
{
    return key.startsWith(QStringLiteral("crop_"))
        || key == QStringLiteral("straighten_deg")
        || key == QStringLiteral("rotate_quadrant")
        || key == QStringLiteral("flip_h")
        || key == QStringLiteral("flip_v")
        || key == QStringLiteral("spots");
}

QVariantMap withoutPerPhotoKeys(const QVariantMap& controls)
{
    QVariantMap out;
    for (auto it = controls.cbegin(); it != controls.cend(); ++it)
        if (!isPerPhotoKey(it.key())) out.insert(it.key(), it.value());
    return out;
}

QVariantMap withLookApplied(QVariantMap target, const QVariantMap& look)
{
    for (auto it = look.cbegin(); it != look.cend(); ++it)
        if (!isPerPhotoKey(it.key())) target.insert(it.key(), it.value());
    return target;
}

dfee::GeometryParams geometryFromControls(const QVariantMap& controls)
{
    dfee::GeometryParams g;
    g.crop_x = static_cast<float>(controls.value("crop_x", 0.0).toDouble());
    g.crop_y = static_cast<float>(controls.value("crop_y", 0.0).toDouble());
    g.crop_w = static_cast<float>(controls.value("crop_w", 1.0).toDouble());
    g.crop_h = static_cast<float>(controls.value("crop_h", 1.0).toDouble());
    g.straighten_deg = static_cast<float>(controls.value("straighten_deg", 0.0).toDouble());
    g.rotate_quadrant = controls.value("rotate_quadrant", 0).toInt();
    g.flip_h = controls.value("flip_h", false).toBool();
    g.flip_v = controls.value("flip_v", false).toBool();
    return g;
}

QPointF sourceToView(const QVariantMap& controls, int sourceWidth, int sourceHeight, QPointF source)
{
    if (sourceWidth <= 0 || sourceHeight <= 0) return source;
    const dfee::GeometryParams g = geometryFromControls(controls);
    const auto [outW, outH] = dfee::geometry_output_size(sourceWidth, sourceHeight, g);
    const dfee::Point2 px{static_cast<float>(source.x() * sourceWidth - 0.5),
                          static_cast<float>(source.y() * sourceHeight - 0.5)};
    const dfee::Point2 out = dfee::map_source_to_output(g, sourceWidth, sourceHeight, px);
    return {(out.x + 0.5) / std::max(1, outW), (out.y + 0.5) / std::max(1, outH)};
}

QPointF viewToSource(const QVariantMap& controls, int sourceWidth, int sourceHeight, QPointF view)
{
    if (sourceWidth <= 0 || sourceHeight <= 0) return view;
    const dfee::GeometryParams g = geometryFromControls(controls);
    const auto [outW, outH] = dfee::geometry_output_size(sourceWidth, sourceHeight, g);
    const dfee::Point2 px{static_cast<float>(view.x() * outW - 0.5), static_cast<float>(view.y() * outH - 0.5)};
    const dfee::Point2 src = dfee::map_output_to_source(g, sourceWidth, sourceHeight, px);
    return {(src.x + 0.5) / sourceWidth, (src.y + 0.5) / sourceHeight};
}

double sourceLongEdgeToViewWidth(const QVariantMap& controls, int sourceWidth, int sourceHeight, double radius)
{
    if (sourceWidth <= 0 || sourceHeight <= 0) return radius;
    const auto [outW, outH] = dfee::geometry_output_size(sourceWidth, sourceHeight, geometryFromControls(controls));
    (void)outH;
    return radius * std::max(sourceWidth, sourceHeight) / std::max(1, outW);
}
