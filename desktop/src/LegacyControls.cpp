#include "LegacyControls.h"

#include <QtGlobal>

const QStringList& legacyControlKeys()
{
    // Retired from the main panel: the v1 film tone/colour sliders, Split toning (the
    // film's own cast is Tonal cast now) and the digital HSL mixer (Develop's Color mixer
    // replaced it, 2026-12-04).
    static const QStringList keys = [] {
        QStringList k{"film_contrast", "highlight_rolloff", "shadow_lift", "film_color_density",
                      "emulsion_color_density", "highlight_color_hold", "shadow_color_retention",
                      "cg_crossbalance"};
        for (const char* band : {"red", "orange", "yellow", "green", "aqua", "blue", "purple", "magenta"})
            for (const char* part : {"h", "s", "l"})
                k << QStringLiteral("hsl_%1_%2").arg(QLatin1String(band), QLatin1String(part));
        return k;
    }();
    return keys;
}

bool hasNeutralCastEdit(const QVariantMap& controls)
{
    const QVariantMap character = controls.value(QStringLiteral("film_character")).toMap();
    const QVariantMap crossover = character.value(QStringLiteral("crossover")).toMap();
    return !crossover.value(QStringLiteral("neutral")).toMap().isEmpty();
}

bool hasLegacyEdits(const QVariantMap& controls, const QVariantMap& defaults)
{
    for (const QString& key : legacyControlKeys()) {
        const auto it = controls.constFind(key);
        if (it == controls.cend()) continue;
        if (qAbs(it->toDouble() - defaults.value(key).toDouble()) > 1e-6) return true;
    }
    return hasNeutralCastEdit(controls);
}
