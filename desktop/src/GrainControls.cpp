#include "GrainControls.h"

#include <algorithm>

namespace {
const QStringList& legacyGrainKeys()
{
    static const QStringList keys{"grain_strength", "grain_size", "grain_roughness"};
    return keys;
}
}  // namespace

QVariantMap grainControlDefaults()
{
    return {{"grain_amount_rel", -1.0}, {"grain_size_rel", -1.0}, {"grain_character", -1.0}};
}

const QHash<QString, QPair<double, double>>& grainControlRanges()
{
    static const QHash<QString, QPair<double, double>> ranges{
        {"grain_amount_rel", {0.0, 200.0}},
        {"grain_size_rel", {0.0, 200.0}},
        {"grain_character", {0.0, 100.0}},
    };
    return ranges;
}

const QHash<QString, QString>& grainControlLabels()
{
    static const QHash<QString, QString> labels{
        {"grain_amount_rel", "Grain amount"},
        {"grain_size_rel", "Grain size"},
        {"grain_character", "Grain character"},
    };
    return labels;
}

void setGrainAuto(QVariantMap& controls, bool enabled)
{
    controls.insert("grain_auto", enabled);
    for (const QString& key : legacyGrainKeys()) controls.insert(key, -1.0);
    controls.insert("grain_amount_rel", enabled ? -1.0 : 100.0);
    controls.insert("grain_size_rel", enabled ? -1.0 : 100.0);
    controls.insert("grain_character", enabled ? -1.0 : 50.0);
}

bool setGrainRelative(QVariantMap& controls, const QString& key, double value)
{
    const auto range = grainControlRanges().constFind(key);
    if (range == grainControlRanges().cend()) return false;
    const double bounded = std::clamp(value, range->first, range->second);
    bool legacy = false;
    for (const QString& k : legacyGrainKeys()) legacy = legacy || controls.value(k, -1.0).toDouble() >= 0.0;
    if (!legacy && controls.contains(key) && qFuzzyCompare(controls.value(key).toDouble() + 1.0, bounded + 1.0))
        return false;
    controls.insert(key, bounded);
    for (const QString& k : legacyGrainKeys()) controls.insert(k, -1.0);
    return true;
}
