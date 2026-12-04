#include "LegacyControls.h"

#include <QtGlobal>

const QStringList& legacyControlKeys()
{
    static const QStringList keys{"film_contrast", "highlight_rolloff", "shadow_lift", "film_color_density",
                                  "emulsion_color_density", "highlight_color_hold", "shadow_color_retention"};
    return keys;
}

bool hasLegacyEdits(const QVariantMap& controls, const QVariantMap& defaults)
{
    for (const QString& key : legacyControlKeys()) {
        const auto it = controls.constFind(key);
        if (it == controls.cend()) continue;
        if (qAbs(it->toDouble() - defaults.value(key).toDouble()) > 1e-6) return true;
    }
    return false;
}
