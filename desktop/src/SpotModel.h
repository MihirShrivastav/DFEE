#pragma once

#include "dfee/renderer.hpp"
#include "dfee/spots.hpp"

#include <QPointF>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <vector>

// Spot removal on the desktop side: the stored form of a photo's spots (a list of
// maps in its controls), the rule that keeps per-photo keys out of looks, and the
// mapping between source coordinates (where spots live) and the framed view.

// A new spot with the engine's defaults: Auto mode, no source yet, feather 0.5, opacity 1.
[[nodiscard]] QVariantMap makeSpot(const QString& id, double x, double y, double radius);
// The list with spot `id` changed by `fields` (only spot fields are taken; values are clamped).
[[nodiscard]] QVariantList withSpotUpdated(QVariantList spots, const QString& id, const QVariantMap& fields);
[[nodiscard]] QVariantList withoutSpot(QVariantList spots, const QString& id);
// The same spots under new ids, for syncing to other photos.
[[nodiscard]] QVariantList withFreshIds(QVariantList spots, const std::function<QString()>& newId);
[[nodiscard]] std::vector<dfee::Spot> engineSpots(const QVariantList& spots);

// Crop, rotation and spots belong to one photo: Copy look, presets and Paste skip them.
[[nodiscard]] bool isPerPhotoKey(const QString& key);
[[nodiscard]] QVariantMap withoutPerPhotoKeys(const QVariantMap& controls);
// `target` with every look key of `look` applied; per-photo keys keep target's values.
[[nodiscard]] QVariantMap withLookApplied(QVariantMap target, const QVariantMap& look);

[[nodiscard]] dfee::GeometryParams geometryFromControls(const QVariantMap& controls);
// Normalised source point <-> normalised point in the framed (cropped/rotated) view.
[[nodiscard]] QPointF sourceToView(const QVariantMap& controls, int sourceWidth, int sourceHeight, QPointF source);
[[nodiscard]] QPointF viewToSource(const QVariantMap& controls, int sourceWidth, int sourceHeight, QPointF view);
// A radius stored as a fraction of the source long edge, as a fraction of the view width.
[[nodiscard]] double sourceLongEdgeToViewWidth(const QVariantMap& controls, int sourceWidth, int sourceHeight, double radius);
