#pragma once

#include <QStringList>
#include <QVariantMap>

// Controls retired from the main panel (spec 2026-12-04 §5). Old edits keep and apply them;
// the inspector shows them under "Earlier adjustments" only when one is non-default.
const QStringList& legacyControlKeys();
// True when any legacy key present in controls differs from its default.
bool hasLegacyEdits(const QVariantMap& controls, const QVariantMap& defaults);
// True when film_character carries a per-zone neutral cast (the retired Neutral crossover).
bool hasNeutralCastEdit(const QVariantMap& controls);
