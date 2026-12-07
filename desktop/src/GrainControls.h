#pragma once

#include <QHash>
#include <QPair>
#include <QString>
#include <QVariantMap>

// Grain edit keys, relative to the film: Amount and Size 0-200 (100 = this film's own),
// Character 0-100 (50 = this film's own); -1 means "follow the film" (Match film speed).
// The legacy absolute keys (grain_strength, grain_size, grain_roughness) are only read from
// old edits; the engine migrates them. Pure helpers, testable without an engine session.

QVariantMap grainControlDefaults();
const QHash<QString, QPair<double, double>>& grainControlRanges();
const QHash<QString, QString>& grainControlLabels();
// Match film speed on: all grain keys follow the film. Off: the sliders start at the film's
// own values (100/100/50), with no engine round-trip.
void setGrainAuto(QVariantMap& controls, bool enabled);
// Sets one relative key (clamped) and retires the legacy absolute keys of an old edit.
// Returns false when `key` is not a relative grain key or the value did not change.
bool setGrainRelative(QVariantMap& controls, const QString& key, double value);
